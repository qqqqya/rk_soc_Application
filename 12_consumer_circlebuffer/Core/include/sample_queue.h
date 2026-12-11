#ifndef SAMPLE_QUEUE_H
#define SAMPLE_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <pthread.h>

// V1: 固定大小的有界环形缓冲区。下一阶段可以修改容量和溢出策略。
#define SAMPLE_QUEUE_CAPACITY 32U
#define SAMPLE_BATCH_SIZE 10U


/// @brief 样本结构体，包含采样序号、时间戳、角度、转速。
typedef struct {
    uint32_t seq;           // 采样序号：用于发现间断、丢样
    uint64_t time_ns;       // CLOCK_MONOTONIC 时间戳（纳秒）
    double angle_deg;       // 模拟角度，后续替换 AS5047P 真实读数
    double rpm;             // 模拟转速
} sample_t;

/// @brief 样本队列结构体，包含样本数组、头尾指针、有效样本数、关闭标志、成功入队数量、丢弃数量、成功出队数量、互斥锁、条件变量。
typedef struct {
    sample_t items[SAMPLE_QUEUE_CAPACITY];// circle buf容量32  样本存储数组
    size_t head;            // 下一个读取位置
    size_t tail;            // 下一个写入位置
    size_t count;           // 当前有效样本数
    bool closed;            // 生产者不会再放入数据，通知消费者退出
    uint64_t accepted;      // 成功入队数量
    uint64_t dropped;       // 队列满时丢弃的新样本数量
    uint64_t consumed;      // 成功出队数量
    pthread_mutex_t mutex;  // 保护上述共享状态和 items
    pthread_cond_t not_empty; // 消费者等待足够数量的样本--队列非空cond-条件变量
} sample_queue_t;

/** @brief 队列统计信息 */
typedef struct {
    uint64_t accepted;      // 成功入队数量
    uint64_t dropped;       // 队列满时丢弃的新样本数量
    uint64_t consumed;      // 成功出队数量
    size_t   remaining;     // 当前有效样本数
    bool closed;
} queue_stats_t;

int queue_init(sample_queue_t *q);
void queue_destroy(sample_queue_t *q);

// 返回 1=成功，0=队列满已丢弃，-1=错误/队列已经关闭
int queue_push(sample_queue_t *q, const sample_t *sample);

// 等待至少 min_batch 条；关闭后允许取走不足 min_batch 的余量。
// 返回 >0=实际出队数量，0=关闭且已空，-1=错误。
int queue_pop_batch(sample_queue_t *q, sample_t *out,
                    size_t out_capacity, size_t min_batch);

// 生产者结束时调用，唤醒等待在条件变量上的消费者。
void queue_close(sample_queue_t *q);
void queue_get_stats(sample_queue_t *q, queue_stats_t *stats);

#endif
