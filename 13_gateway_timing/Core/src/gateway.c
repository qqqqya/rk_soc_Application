#define _POSIX_C_SOURCE 200809L
#include "gateway.h"
#include "as5047p.h"
#include "spi.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <unistd.h>
#include <inttypes.h>

// 暂时沿用用户编码器模块中定义的进程退出标志。
// 以后移到 main/gateway 模块，避免驱动层管理进程生命周期。
extern volatile sig_atomic_t g_running;

/** @brief 读取单调时钟，返回纳秒。 */
static uint64_t mono_ns(void){
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0){
        return 0;
    }
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/** @brief 为绝对截止时刻增加指定的毫秒数，正确处理纳秒进位。 */
static void timespec_add_ms(struct timespec *ts, int ms){
    ts->tv_sec += ms / 1000;
    ts->tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L){
        ts->tv_sec += ts->tv_nsec / 1000000000L;
        ts->tv_nsec %= 1000000000L;
    }
}

/** @brief 对比绝对时刻，>0 表示 a 晚于 b。 */
static int timespec_compare(const struct timespec *a, const struct timespec *b){
    if (a->tv_sec != b->tv_sec){
        return a->tv_sec > b->tv_sec ? 1 : -1;
    }
    return (a->tv_nsec > b->tv_nsec) - (a->tv_nsec < b->tv_nsec);
}

/** @brief 相对睡眠：每轮工作结束后等待固定时长，会累积处理时间。 */
static int sleep_relative_ms(int ms){
    struct timespec req = {
        .tv_sec = ms / 1000,
        .tv_nsec = (long)(ms % 1000) * 1000000L
    };
    while (nanosleep(&req, &req) < 0){
        if (errno != EINTR){
            return -1;
        }
        if (!g_running){
            return 0;
        }
    }
    return 0;
}

/** @brief 单调时钟绝对睡眠：EINTR 后沿用原截止时刻，避免漂移。 */
static int sleep_absolute_until(const struct timespec *deadline){
    while (g_running){
        // clock_nanosleep 返回错误码本身，不能用 errno 判断失败。
        int rc = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, deadline, NULL);
        if (rc == 0){
            return 0;
        }
        if (rc != EINTR){
            fprintf(stderr, "clock_nanosleep: %s\n", strerror(rc));
            return -1;
        }
    }
    return 0;
}

/** @brief 更新一次采样尝试间隔统计。 */
static void record_interval(gateway_t *app, uint64_t interval){
    if (app->interval_count == 0 || interval < app->interval_min_ns){
        app->interval_min_ns = interval;
    }
    if (interval > app->interval_max_ns){
        app->interval_max_ns = interval;
    }
    app->interval_sum_ns += interval;
    app->interval_count++;
}

/** @brief 周期采集生产者：真实 SPI 读取、算法计算、入队。 */
static void *producer_thread(void *arg){
    gateway_t *app = (gateway_t *)arg;
    encoder_state_t encoder;
    encoder_init(&encoder);

    struct timespec deadline;
    if (clock_gettime(CLOCK_MONOTONIC, &deadline) != 0){
        perror("clock_gettime");
        queue_close(&app->queue);
        return NULL;
    }
    uint64_t previous_start_ns = 0;

    for (int i = 1; i <= app->sample_total && g_running; ++i){
        uint64_t attempt_start_ns = mono_ns();
        app->attempted++;
        if (previous_start_ns != 0 && attempt_start_ns > previous_start_ns){
            record_interval(app, attempt_start_ns - previous_start_ns);
        }
        previous_start_ns = attempt_start_ns;

        uint16_t raw = 0;
        uint64_t spi_start_ns = mono_ns();
        int status = as5047p_read_register(app->spifd, AS5047P_REG_ANGLECOM, &raw);
        uint64_t sample_time_ns = mono_ns();  // SPI 传输结束的时间戳
        uint64_t spi_ns = sample_time_ns >= spi_start_ns ? sample_time_ns - spi_start_ns : 0;
        app->spi_time_sum_ns += spi_ns;
        if (spi_ns > app->spi_time_max_ns){
            app->spi_time_max_ns = spi_ns;
        }

        if (status != 0){
            // 区分真实硬件读取失败与队列容量不足导致的丢弃。
            app->spi_errors++;
        }else{
            int update_result = encoder_update(&encoder, raw, sample_time_ns);
            if (update_result < 0){
                app->encoder_errors++;
            }else{
                sample_t sample = {
                    .seq = (uint32_t)i,
                    .time_ns = sample_time_ns,
                    .angle_deg = encoder.angle_deg,
                    .rpm = encoder.rpm
                };
                app->generated++;
                int rc = queue_push(&app->queue, &sample);
                if (rc < 0){
                    fprintf(stderr, "queue_push failed\n");
                    break;
                }
                // rc=0 时队列内部自动累计 dropped；采集线程不中断。
            }
        }

        // 此处统一处理采样成功和失败路径，避免失败时跳过周期等待。
        if (!g_running){
            break;
        }
        if (app->use_absolute_schedule){
            timespec_add_ms(&deadline, app->sample_period_ms);
            struct timespec now;
            if (clock_gettime(CLOCK_MONOTONIC, &now) != 0){
                perror("clock_gettime");
                break;
            }
            // 工作耗时超过一个周期时，跳过已错过的截止时刻，防止追赶性突发采样。
            while (timespec_compare(&deadline, &now) <= 0){
                app->deadline_misses++;
                timespec_add_ms(&deadline, app->sample_period_ms);
            }
            if (sleep_absolute_until(&deadline) != 0){
                break;
            }
        }else{
            if (sleep_relative_ms(app->sample_period_ms) != 0){
                perror("nanosleep");
                break;
            }
        }
    }

    // 不管正常结束还是异常退出，都应通知消费者不再产生新数据。
    queue_close(&app->queue);
    puts("[SAMPLE] producer finished; queue closed");
    return NULL;
}

/** @brief 消费者：将队列数据复制到私有 batch 后，在锁外模拟业务耗时。 */
static void *consumer_thread(void *arg){
    gateway_t *app = (gateway_t *)arg;
    sample_t batch[SAMPLE_BATCH_SIZE];
    unsigned batch_no = 0;

    while (1){
        int n = queue_pop_batch(&app->queue, batch,
                                SAMPLE_BATCH_SIZE, SAMPLE_BATCH_SIZE);
        if (n < 0){
            fprintf(stderr, "queue_pop_batch failed\n");
            break;
        }
        if (n == 0){
            break;
        }
        batch_no++;
        printf("[UPLOAD] batch=%u n=%d first=%u last=%u angle=%.3f rpm=%.3f\n",
               batch_no, n, batch[0].seq, batch[n-1].seq,
               batch[0].angle_deg, batch[0].rpm);

        // 这里不持有 queue.mutex，模拟慢速网络/日志处理。
        if (sleep_relative_ms(app->upload_process_ms) != 0){
            perror("consumer nanosleep");
            break;
        }
        app->uploaded += (uint64_t)n;
    }
    puts("[UPLOAD] consumer finished");
    return NULL;
}

/** @brief 启动/回收线程并核对计数守恒；关闭并释放 SPI 和队列资源。 */
int gateway_run(int upload_process_ms, int use_absolute_schedule){
    int fd = as5047p_init();  // 必须是 int，-1 是合法失败约定
    if (fd < 0){
        fprintf(stderr, "AS5047P initialization failed\n");
        return 1;
    }
    gateway_t app = {
        .spifd = fd,
        .sample_period_ms = 10,
        .upload_process_ms = upload_process_ms,
        .sample_total = 100,
        .use_absolute_schedule = use_absolute_schedule
    };

    if (queue_init(&app.queue) != 0){
        fprintf(stderr, "queue_init failed\n");
        close(fd);
        return 1;
    }
    pthread_t consumer;
    pthread_t producer;
    int rc = pthread_create(&consumer, NULL, consumer_thread, &app);
    if (rc != 0){
        fprintf(stderr, "pthread_create consumer: %s\n", strerror(rc));
        queue_destroy(&app.queue);
        close(fd);
        return 1;
    }
    rc = pthread_create(&producer, NULL, producer_thread, &app);
    if (rc != 0){
        fprintf(stderr, "pthread_create producer: %s\n", strerror(rc));
        queue_close(&app.queue);
        pthread_join(consumer, NULL);
        queue_destroy(&app.queue);
        close(fd);
        return 1;
    }

    pthread_join(producer, NULL);
    pthread_join(consumer, NULL);

    queue_stats_t stats;
    queue_get_stats(&app.queue, &stats);
    double avg_ms = app.interval_count ? (double)app.interval_sum_ns / app.interval_count / 1e6 : 0.0;
    double min_ms = app.interval_count ? (double)app.interval_min_ns / 1e6 : 0.0;
    double max_ms = app.interval_count ? (double)app.interval_max_ns / 1e6 : 0.0;
    double avg_spi_ms = app.attempted ? (double)app.spi_time_sum_ns / app.attempted / 1e6 : 0.0;

    printf("\n=== SUMMARY ===\n");
    printf("attempted=%" PRIu64 " valid=%" PRIu64 " spi_errors=%" PRIu64 " encoder_errors=%" PRIu64 "\n",
           app.attempted, app.generated, app.spi_errors, app.encoder_errors);
    printf("accepted=%" PRIu64 " dropped=%" PRIu64 " consumed=%" PRIu64 " remaining=%zu processed=%" PRIu64 "\n",
           stats.accepted, stats.dropped, stats.consumed, stats.remaining, app.uploaded);
    printf("interval: avg=%.3fms min=%.3fms max=%.3fms (N=%" PRIu64 ")\n",
           avg_ms, min_ms, max_ms, app.interval_count);
    printf("spi: avg=%.3fms max=%.3fms; missed_deadlines=%" PRIu64 "\n",
           avg_spi_ms, (double)app.spi_time_max_ns / 1e6, app.deadline_misses);

    int ok = (app.attempted == app.generated + app.spi_errors + app.encoder_errors) &&
             (app.generated == stats.accepted + stats.dropped) &&
             (stats.accepted == stats.consumed + stats.remaining) &&
             (stats.consumed == app.uploaded);
    printf("check: attempted=valid+spi_errors+encoder_errors: %s\n",
           app.attempted == app.generated + app.spi_errors + app.encoder_errors ? "PASS" : "FAIL");
    printf("check: generated=accepted+dropped: %s\n",
           app.generated == stats.accepted + stats.dropped ? "PASS" : "FAIL");
    printf("check: accepted=consumed+remaining: %s\n",
           stats.accepted == stats.consumed + stats.remaining ? "PASS" : "FAIL");

    queue_destroy(&app.queue);
    close(fd);
    return ok ? 0 : 1;
}
