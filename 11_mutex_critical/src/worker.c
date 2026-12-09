
#define _GNU_SOURCE

#include "worker.h"

#include <stdio.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>

#include <pthread.h>    // pthread_self() 获取当前线程ID


/**
 * @brief 毫秒级睡眠。
 * @param milliseconds 希望睡眠的时间，单位ms。
 *
 * nanosleep可能被信号中断，因此处理EINTR。
 * 注意：普通Linux不保证实际唤醒时间精确。
 */
static void sleep_ms(int milliseconds){
    struct timespec req = {
        .tv_sec = milliseconds / 1000,
        .tv_nsec = (long)(milliseconds % 1000) * 1000000L
    };

    while (nanosleep(&req, &req) == -1 && errno == EINTR){
        // 继续等待剩余的睡眠时间--nanosleep
    }
}

/**
 * @brief 线程入口函数。
 * @param arg 指向worker_config_t的指针。
 * @return 线程执行结束后返回NULL。
 */
void *worker_run(void *arg){
    const worker_config_t *cfg =
        (const worker_config_t *)arg;

    for (int i = 0; i < cfg->iterations; i++){// 任务执行次数--iterations

        printf("[%s] PID=%ld TID=%ld // PTHREAD=%ld count=%d/%d\n",
               cfg->name,           // task name
               (long)getpid(),      // process ID
               (long)syscall(SYS_gettid),// thread ID
               (long)pthread_self(),       // 另一种获取thread ID的方法
               i + 1,
               cfg->iterations);

        sleep_ms(cfg->period_ms);// 任务执行间隔--sleep_ms
    }

    return NULL;
}
