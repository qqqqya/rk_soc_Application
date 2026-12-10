#include "gateway.h"
#include <stdio.h>
#include <string.h>

/**
 * @brief Linux 采集与通信网关 V1 主程序。
 * @param argc 命令行参数数量。
 * @param argv 支持 normal 或 slow 模式。
 */
int main(int argc, char *argv[]){
    int upload_ms = 50;                             // 正常模式：每批数据处理 50ms
    if (argc > 1){
        if (strcmp(argv[1], "slow") == 0){   // 慢模式：每批数据处理 250ms
            upload_ms = 250;                        // 故意制造消费能力不足，观察队列溢出
        }else if (strcmp(argv[1], "normal") != 0){
            fprintf(stderr, "Usage: %s [normal|slow]\n", argv[0]);
            return 1;
        }
    }

    printf("RK3576 Gateway V1: producer=10ms/sample, consumer=%dms/10samples\n",
           upload_ms);
    printf("Queue capacity=%u, batch size=%u, sample total=100\n",
           SAMPLE_QUEUE_CAPACITY, SAMPLE_BATCH_SIZE);
    return gateway_run(upload_ms);// 运行网关，传入不同mode的upload_ms
}
