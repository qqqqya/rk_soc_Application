#ifndef GATEWAY_H
#define GATEWAY_H

#include "sample_queue.h"
/// @brief 网关结构体，包含采集线程、上传线程、样本队列、采集间隔、上传处理耗时、总样本数量、已采集样本数量、已上传样本数量。
typedef struct {
    int spifd;
    sample_queue_t queue;       /** @brief 样本队列，用于存储采集到的样本。 *
                                包含缓冲区数组 头尾 数据量统计   锁、 condi变量等*/
    int sample_period_ms;       // 模拟采集间隔
    int upload_process_ms;      // 模拟上传端每批数据处理耗时
    int sample_total;           // 要采集的总样本数量
    uint64_t generated;         // 只有生产者写入，join 后由主线程读取
    uint64_t uploaded;          // 只有消费者写入，join 后由主线程读取
} gateway_t;

// 创建生产者与消费者线程，等待退出，并打印统计。
int gateway_run(int upload_process_ms);

#endif
