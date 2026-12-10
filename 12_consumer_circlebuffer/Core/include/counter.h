#ifndef COUNTER_H
#define COUNTER_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

// 三种实验模式：拆开的原子读/写、互斥锁、原子读改写
typedef enum {
    DEMO_SPLIT,
    DEMO_MUTEX,
    DEMO_ATOMIC
} demo_mode_t;

// 同一进程内各线程共享的上下文
typedef struct {
    demo_mode_t             mode;
    atomic_uint_fast64_t    atomic_counter; // 原子计数器
    uint64_t                mutex_counter;  // 互斥锁保护的普通计数器
    pthread_mutex_t         mutex;          // 互斥锁
} shared_counter_t;

// 每个线程独立的参数，但指向同一个共享上下文
typedef struct {
    shared_counter_t *shared;
    unsigned int iterations;
    int worker_id;
} worker_arg_t;

void *counter_worker(void *arg);

#endif
