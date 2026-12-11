#define _POSIX_C_SOURCE 200809L
#include "gateway.h"
#include "mock_sensor.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <time.h>


#include <signal.h>

#include "as5047p.h"
#include "spi.h"
/** @brief 毫秒休眠，处理被信号中断的情况。 */
static void sleep_ms(int ms){
    struct timespec remaining = {
        .tv_sec = ms / 1000,
        .tv_nsec = (long)(ms % 1000) * 1000000L
    };
    while (nanosleep(&remaining, &remaining) == -1 && errno == EINTR){
        // 继续等待剩余时长
    }
}

extern volatile sig_atomic_t g_running;
/** @brief 模拟 SPI 采集线程；不等待网络消费。 */
static void *producer_thread(void *arg){
    gateway_t *app = (gateway_t *)arg;// // 转存传入的网关结构体指针

        // 初始化编码器算法状态
    encoder_state_t encoder;
    encoder_init(&encoder);

    for (int i = 1; i <= app->sample_total && g_running; ++i){
        // sensor 采集数据
        uint16_t raw = 0;
        uint64_t now_ns = 0;
        struct timespec ts = {0};

        // 读取 14 位角度寄存器，并记录采样时刻
        int status = as5047p_read_register(app->spifd, AS5047P_REG_ANGLECOM, &raw);
        clock_gettime(CLOCK_MONOTONIC, &ts);
        now_ns = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;

        // 读取失败则丢弃本次样本
        if (status != 0){
            sleep_ms(app->sample_period_ms);
            continue;
        }

        // 更新角度与转速；result<0 表示本次无法可靠计算
        int result = encoder_update(&encoder, raw, now_ns);
        if (result < 0){
            sleep_ms(app->sample_period_ms);
            continue;
        }

        // 转存采集到的样本--到array sample--后续进行入队
        sample_t sample = {
            .seq = (uint32_t)i,
            .time_ns = now_ns,
            .angle_deg = encoder.angle_deg,
            .rpm = encoder.rpm
        };
        app->generated++;
        // sample_t sample = mock_sensor_read((uint32_t)i);
        // app->generated++;

        // 队列满时记录丢弃，但继续进行下一次采样。
        int rc = queue_push(&app->queue, &sample);// 向队列中入队样本--传感器采集到的data
                            //q->count++  队列中有效数据
        if (rc < 0){
            fprintf(stderr, "[SAMPLE] queue_push failed\n");
            break;
        }
        if (rc == 0){
            printf("[SAMPLE] DROP seq=%u (queue full)\n", sample.seq);
        }

        sleep_ms(app->sample_period_ms);// -------------模拟传感器采样间隔
    }

    // 采集线程结束，向消费者声明不会再产生新数据。
    queue_close(&app->queue);
    puts("[SAMPLE] producer finished; queue closed");
    return NULL;
}

/**
 * @brief 模拟网络上传线程；等待并成批取出采集数据。
 * @note 耗时处理必须在退出队列锁之后执行。
 */
static void *consumer_thread(void *arg){
    gateway_t *app = (gateway_t *)arg;// 转存传入的网关结构体指针，方便后续访问
    sample_t batch[SAMPLE_BATCH_SIZE];
    unsigned batch_no = 0U;// 批次序号

    while (1){
        int n = queue_pop_batch(&app->queue, batch,// 从队列中取出样本--到ram内存 array
                                SAMPLE_BATCH_SIZE, SAMPLE_BATCH_SIZE);
        if (n < 0){
            fprintf(stderr, "[UPLOAD] queue_pop_batch failed\n");
            break;
        }
        if (n == 0){            // 队列已关闭且已排空
            break;
        }
        batch_no++;
        printf("[UPLOAD] batch=%u n=%d seq_first=%u seq_last=%u\n",
               batch_no, n, batch[0].seq, batch[n-1].seq);
        // 打印第一个样本的角度与转速
        // printf("angle_deg: %f rpm: %f\n", batch[0].angle_deg, batch[0].rpm);

        // 模拟上位机发送、日志写盘或业务处理耗时。
        // 不在持锁期间 sleep，避免让采集线程无法入队。
        sleep_ms(app->upload_process_ms);
        app->uploaded += (uint64_t)n;
    }

    // puts("[UPLOAD] consumer finished");
    printf("[UPLOAD] consumer finished");
    return NULL;
}



/** @brief 创建并管理两个线程，完成统计和同步资源释放。 */
int gateway_run(int upload_process_ms){

    uint8_t fd = as5047p_init();
    // if (fd  0){     ？？
    //     fprintf(stderr, "as5047p_init failed\n");
    //     return 1;
    // }

    gateway_t app = {
        .spifd = fd,    //encoder spidev fd
        .sample_period_ms = 10,
        .upload_process_ms = upload_process_ms,// from diff mode upload_ms
        .sample_total = 100,
        .generated = 0,
        .uploaded = 0
    };// 初始化网关结构体 五个参数 + 队列init
    if (queue_init(&app.queue) != 0){// 初始化队列
        fprintf(stderr, "queue_init failed\n");
        return 1;
    }

    pthread_t producer;
    pthread_t consumer;

    // 先创建消费者：它会在 pthread_cond_wait 中等待样本。
    int rc = pthread_create(&consumer, NULL, consumer_thread, &app);
    if (rc != 0){
        fprintf(stderr, "pthread_create consumer: %s\n", strerror(rc));
        queue_destroy(&app.queue);
        return 1;
    }

    rc = pthread_create(&producer, NULL, producer_thread, &app);
    if (rc != 0){
        fprintf(stderr, "pthread_create producer: %s\n", strerror(rc));
        queue_close(&app.queue);
        pthread_join(consumer, NULL);
        queue_destroy(&app.queue);
        return 1;
    }

    // join 保证两个线程结束后，主线程才统计最终结果并销毁队列。
    pthread_join(producer, NULL);
    pthread_join(consumer, NULL);

    queue_stats_t stats;
    queue_get_stats(&app.queue, &stats);// 获取队列统计信息

    printf("\n=== SUMMARY ===\n");
    printf("generated=%llu accepted=%llu dropped=%llu consumed=%llu remaining=%zu uploaded=%llu\n",
           (unsigned long long)app.generated,
           (unsigned long long)stats.accepted,
           (unsigned long long)stats.dropped,
           (unsigned long long)stats.consumed,
           stats.remaining,
           (unsigned long long)app.uploaded);
    printf("check: generated == accepted + dropped : %s\n",
           app.generated == stats.accepted + stats.dropped ? "PASS" : "FAIL");
    printf("check: accepted == consumed + remaining : %s\n",
           stats.accepted == stats.consumed + stats.remaining ? "PASS" : "FAIL");

    queue_destroy(&app.queue);
    return (app.generated == stats.accepted + stats.dropped &&
            stats.accepted == stats.consumed + stats.remaining &&
            stats.consumed == app.uploaded) ? 0 : 1;
}
