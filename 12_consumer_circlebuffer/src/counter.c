#include "counter.h"

#include <sched.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief 每个线程重复对共享计数器加一。
 * @param arg 指向本线程的 worker_arg_t。
 * @return NULL，供 pthread_join 回收。
 */
void *counter_worker(void *arg){
    worker_arg_t *ctx = (worker_arg_t *)arg;
    shared_counter_t *shared = ctx->shared;

    for (unsigned int i = 0; i < ctx->iterations; ++i){
        if (shared->mode == DEMO_SPLIT){
            // 错误的逻辑：单次原子读和原子写，并不等于整体“加一”是原子的。
            // 本模式刻意展示“丢失更新”；没有 C 语言数据竞争的未定义行为。
            uint_fast64_t old = atomic_load_explicit(// 第一步：原子读取共享计数器
                &shared->atomic_counter, memory_order_relaxed);   //load 进行读取

            // 放大线程交错的机会。它不是互斥和同步手段。
            if ((i & 31U) == 0U){
                sched_yield();// 让出cpu  yield 人为增加线程交错执行的机会
            }

            atomic_store_explicit(//第二步：加一  写回共享计数器
                &shared->atomic_counter, old + 1, memory_order_relaxed);
///先读取当前值，再加一，最后写回共享计数器

        }else if (shared->mode == DEMO_MUTEX){
            // 临界区：任何时刻至多有一个线程持有这把互斥锁。
            int rc = pthread_mutex_lock(&shared->mutex);// 加锁  请求获得锁/没有阻塞等
            if (rc != 0){
                fprintf(stderr, "worker %d: mutex_lock: %s\n",
                        ctx->worker_id, strerror(rc));
                return NULL;
            }

            shared->mutex_counter++;//执行加一操作

            rc = pthread_mutex_unlock(&shared->mutex);// 解锁
            if (rc != 0){
                fprintf(stderr, "worker %d: mutex_unlock: %s\n",
                        ctx->worker_id, strerror(rc));
                return NULL;
            }
        }else{
            // 整个读-改-写由一个原子操作完成，不会丢失更新。
            atomic_fetch_add_explicit(  //RMW操作 加的var=1；
                &shared->atomic_counter, 1, memory_order_relaxed);
        }
    }

    printf("worker %d finished\n", ctx->worker_id);
    return NULL;
}
