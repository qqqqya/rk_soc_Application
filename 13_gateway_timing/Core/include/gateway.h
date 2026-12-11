#ifndef GATEWAY_H
#define GATEWAY_H

#include <stdint.h>
#include "sample_queue.h"

/** @brief 网关上下文：生产者/消费者持有同一个实例的指针。 */
typedef struct {
    int spifd;                         // SPI 文件描述符；失败时必须检查 <0
    sample_queue_t queue;             // 线程安全环形队列
    int sample_period_ms;             // 目标采样周期，10ms
    int upload_process_ms;            // 模拟消费者耗时，normal=50ms/slow=250ms
    int sample_total;                 // 采样尝试总次数
    int use_absolute_schedule;       // 1=单调时钟绝对调度，0=相对休眠

    // 仅由生产者写入，join 后由主线程读取。
    uint64_t attempted;               // 采样尝试数
    uint64_t spi_errors;              // SPI 读取失败数
    uint64_t encoder_errors;          // 算法更新失败数
    uint64_t generated;               // 有效样本数
    uint64_t uploaded;                // 模拟业务处理完成数，不代表真实网络上传

    // 测量相邻两次采样尝试起始时刻的间隔。
    uint64_t interval_count;
    uint64_t interval_sum_ns;
    uint64_t interval_min_ns;
    uint64_t interval_max_ns;
    uint64_t spi_time_sum_ns;
    uint64_t spi_time_max_ns;
    uint64_t deadline_misses;         // 截止时刻已错过，累计跳过的周期数
} gateway_t;

int gateway_run(int upload_process_ms, int use_absolute_schedule);

#endif
