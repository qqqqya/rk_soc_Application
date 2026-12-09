#define _POSIX_C_SOURCE 200809L

#include "counter.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define WORKER_COUNT 4
#define ITERATIONS_PER_WORKER 100000U

static double monotonic_seconds(void){
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0){
        return -1.0;
    }
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1000000000.0;
}

int main(int argc, char *argv[]){
    demo_mode_t mode = DEMO_SPLIT;
    /* 模式对比 解析命令行参数 */
    if (argc > 1){
        if (strcmp(argv[1], "split") == 0){
            mode = DEMO_SPLIT;
        }else if (strcmp(argv[1], "mutex") == 0){
            mode = DEMO_MUTEX;
        }else if (strcmp(argv[1], "atomic") == 0){
            mode = DEMO_ATOMIC;
        }else{
            fprintf(stderr, "Usage: %s [split|mutex|atomic]\n", argv[0]);
            return 1;
        }
    }

    shared_counter_t shared = {.mode = mode, .mutex_counter = 0};// 初始化互斥锁计数器为0
    atomic_init(&shared.atomic_counter, 0);// 初始化原子计数器为0

    int rc = pthread_mutex_init(&shared.mutex, NULL);// 初始化互斥锁
    if (rc != 0){
        fprintf(stderr, "pthread_mutex_init: %s\n", strerror(rc));
        return 1;
    }

    pthread_t threads[WORKER_COUNT];// 创建工作线程数组    // 线程ID（句柄）
    worker_arg_t args[WORKER_COUNT];                    // 传入线程函数的参数
    int created = 0;                                    // 已创建线程数
    double start = monotonic_seconds();// 记录开始时间

    for (int i = 0; i < WORKER_COUNT; ++i){
        // 初始化每一个线程对应的 函数传入参数
        args[i].shared = &shared;                       // 传入共享结构体指针
        args[i].iterations = ITERATIONS_PER_WORKER;
        args[i].worker_id = i;

        // 线程id  线程属性  线程函数  传入函数参数
        rc = pthread_create(&threads[i], NULL, counter_worker, &args[i]);
        if (rc != 0){
            fprintf(stderr, "pthread_create: %s\n", strerror(rc));
            break;
        }
        created++;
    }

    // 回收所有成功创建的工作线程，之后才读取最终结果和销毁资源。
    for (int i = 0; i < created; ++i){
        pthread_join(threads[i], NULL);
    }

    uint64_t result = (mode == DEMO_MUTEX)              // 实际加了多少次
        ? shared.mutex_counter/*如果是mutex模式 则result=互斥锁计数器
                                否则读出原子计数器的值*/
        : (uint64_t)atomic_load_explicit(
            &shared.atomic_counter, memory_order_relaxed);// 原子读取共享计数器

    uint64_t expected = (uint64_t)created * ITERATIONS_PER_WORKER;  // 预期结果 40000
    double elapsed = monotonic_seconds() - start;                   // 记录耗时间

    const char *mode_name = (mode == DEMO_SPLIT) ? "split" :            //max = (a > b) ? a : b;
                            (mode == DEMO_MUTEX) ? "mutex" : "atomic";//判断输入的字符模式
    printf("MODE=%s, threads=%d, each=%u\n",
           mode_name, created, ITERATIONS_PER_WORKER);
    printf("EXPECTED=%" PRIu64 ", ACTUAL=%" PRIu64
           ", LOST=%" PRIu64 ", ELAPSED=%.4fs\n",
           expected, result, expected - result, elapsed);

    pthread_mutex_destroy(&shared.mutex);    // 销毁互斥锁
    if (created != WORKER_COUNT){
        return 1;
    }
    // split 模式出现 LOST>0 是预期的教学现象；不把它作为进程出错。
    return 0;
}
