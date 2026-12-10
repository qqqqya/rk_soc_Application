#include "sample_queue.h"
#include <string.h>

/** @brief 初始化环形队列及线程同步资源。主要初始化互斥锁和条件变量
 * 原本的cir buf 直接定义结构体即可
 * 实际上队列是用msgget得到的 */
int queue_init(sample_queue_t *q){
    if (q == NULL){
        return -1;
    }
    memset(q, 0, sizeof(*q));

    // 初始化互斥锁和条件变量-非空
    if (pthread_mutex_init(&q->mutex, NULL) != 0){
        return -1;
    }
    if (pthread_cond_init(&q->not_empty, NULL) != 0){
        pthread_mutex_destroy(&q->mutex);// 创建失败，销毁互斥锁
        return -1;
    }
    return 0;
}

/** @brief 销毁同步资源；必须等所有工作线程退出后才能调用。 */
void queue_destroy(sample_queue_t *q){
    pthread_cond_destroy(&q->not_empty);
    pthread_mutex_destroy(&q->mutex);
}

/**
 * @brief 生产者入队（非阻塞，队列满时丢弃最新样本）。
 * @return 1=入队成功；0=满队列丢弃；-1=队列关闭或错误。
 */
int queue_push(sample_queue_t *q, const sample_t *sample){
    if (q == NULL || sample == NULL){
        return -1;
    }
    if (pthread_mutex_lock(&q->mutex) != 0){
        return -1;
    }

    int result = 1;
    if (q->closed){
        result = -1;
    }else if (q->count == SAMPLE_QUEUE_CAPACITY){// 队列已满  多余的数据丢弃
        q->dropped++;// 这是一个明确的数据丢弃策略，而不是发生内存覆盖。
        result = 0;
    }else{
        q->items[q->tail] = *sample;
        q->tail = (q->tail + 1U) % SAMPLE_QUEUE_CAPACITY;   //写入队列tail指针++
        q->count++;
        q->accepted++;

        // 在同一把锁下修改谓词（count--条件变量）
        pthread_cond_signal(&q->not_empty);// 通知已经进行等待的线程检查条件
    }

    pthread_mutex_unlock(&q->mutex);
    return result;
}

/**
 * @brief 消费者批量出队，队列为空或不足一批时通过条件变量等待。
 * @note pthread_cond_wait 会原子地释放 mutex 并进入等待，
 *       返回前重新获得 mutex；必须在 while 中重新检查条件。
 * @return 大于0=本次出队样本数，0=关闭且已空，-1=参数或同步错误。
 */
int queue_pop_batch(sample_queue_t *q, sample_t *out,size_t out_capacity, size_t min_batch){
    if (q == NULL || out == NULL || min_batch == 0U ||
        out_capacity < min_batch || out_capacity > SAMPLE_QUEUE_CAPACITY){
        return -1;
    }
    if (pthread_mutex_lock(&q->mutex) != 0){
        return -1;
    }

    // queue count 需要大于等于 min_batch=10 才能出队
        // 必须使用 while：醒来并不意味着条件已经满足。
    while (q->count < min_batch && !q->closed){
        // 返回值 0 表示等待成功 cond-条件变量被唤醒 获取到mutex
        if (pthread_cond_wait(&q->not_empty, &q->mutex) != 0){// 等待队列非空
            pthread_mutex_unlock(&q->mutex);// 等待失败ret!=0，释放mutex
            return -1;
        }
    }
        // queue 关闭且空 → 正常退出   
    if (q->count == 0U && q->closed){
        pthread_mutex_unlock(&q->mutex);// 释放mutex
        return 0;
    }

    // 正常时从queue中取一批；关闭后可以取少于一批的残余数据。
    size_t n = (q->count < out_capacity) ? q->count : out_capacity;
    for (size_t i = 0; i < n; ++i){
        out[i] = q->items[q->head];// 环形队列中取出样本 --到ram内存 array
        q->head = (q->head + 1U) % SAMPLE_QUEUE_CAPACITY;
    }
    q->count -= n;
    q->consumed += n;
    pthread_mutex_unlock(&q->mutex);
    return (int)n;
}

/** @brief 关闭队列，并唤醒可能等待数据的消费者。 */
void queue_close(sample_queue_t *q){
    pthread_mutex_lock(&q->mutex);
    q->closed = true;
    pthread_cond_broadcast(&q->not_empty);//消费者知道"没数据了，也不会再有了"，
    pthread_mutex_unlock(&q->mutex);
}

/** @brief 获取队列统计值，复制时对共享状态加锁。 */
void queue_get_stats(sample_queue_t *q, queue_stats_t *stats){
    pthread_mutex_lock(&q->mutex);
    stats->accepted = q->accepted;
    stats->dropped = q->dropped;
    stats->consumed = q->consumed;
    stats->remaining = q->count;
    stats->closed = q->closed;
    pthread_mutex_unlock(&q->mutex);
}
