#ifndef WORKER_H
#define WORKER_H

// 每个线程的配置参数
typedef struct {
    const char *name;   // 线程任务名称
    int period_ms;      // 任务执行间隔
    int iterations;     // 总执行次数
} worker_config_t;

// pthread 使用的线程入口函数
void *worker_run(void *arg);

#endif