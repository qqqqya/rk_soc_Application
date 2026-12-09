
#define _POSIX_C_SOURCE 200809L

#include "worker.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/**
 * @brief 获取单调时钟时间，单位秒。
 * @return 单调时钟秒数；失败返回-1。
 */
static double monotonic_seconds(void){
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0){
        return -1.0;
    }

    return (double)ts.tv_sec +
           (double)ts.tv_nsec / 1000000000.0;
}

/**
 * @brief 双任务串行与并发对比实验。--并行parallel
 */
int main(int argc, char *argv[]){
    int serial = (argc > 1 &&                     //argument count Vector
        strcmp(argv[1], "--serial") == 0);//判断是否为串行模式

    // 模拟100ms周期的数据采集任务
    worker_config_t sample = {
        .name = "SAMPLE ",   // 任务名称
        .period_ms = 100,   // 任务执行间隔
        .iterations = 20
    };

    // 模拟500ms周期的网络通信任务
    worker_config_t network = {
        .name = "NETWORK",      // 任务名称
        .period_ms = 500,       // 任务执行间隔
        .iterations = 10
    };

    double t0 = monotonic_seconds();

    printf("Mode: %s\n",
           serial ? "serial" : "threads");//打印当前模式

    /// 串行模式  并行两种对比（多线程）
    if (serial){
        // 串行：先执行采集任务，再执行网络任务
        worker_run(&sample);        // 给任务函数传入两个 配置的任务参数
        worker_run(&network);
    }else{
        pthread_t sample_thread;    //线程ID（句柄）
        pthread_t network_thread;

        // 创建采集线程------创建采集线程，执行数据采集任务
        int rc = pthread_create(
            &sample_thread,
            NULL,
            worker_run,
            &sample
        );
        if (rc != 0){
            fprintf(stderr,
                    "Create sample thread: %s\n",
                    strerror(rc));
            return 1;
        }
        // 创建网络线程
        rc = pthread_create(
            &network_thread,
            NULL,
            worker_run,
            &network
        );
        if (rc != 0){//创建成功时返回 0
            fprintf(stderr,
                    "Create network thread: %s\n",
                    strerror(rc));

            pthread_join(sample_thread, NULL);
            return 1;
        }
        // 等待两个工作线程全部执行结束
        pthread_join(sample_thread, NULL);
        pthread_join(network_thread, NULL);//等待  避免main完成之后强杀其他线程
    }

    double t1 = monotonic_seconds();
    if (t0 >= 0.0 && t1 >= 0.0){
        printf("Total elapsed: %.3f seconds\n",
               t1 - t0);
    }

    return 0;
}
