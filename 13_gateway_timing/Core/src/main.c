#include "gateway.h"
#include <stdio.h>
#include <string.h>

/** @brief 入口：./program [normal|slow] [relative|absolute] */
int main(int argc, char *argv[]){
    int upload_ms = 50;
    int absolute = 1;

    if (argc > 3){
        fprintf(stderr, "Usage: %s [normal|slow] [relative|absolute]\n", argv[0]);
        return 1;
    }
    if (argc > 1){
        if (strcmp(argv[1], "slow") == 0){
            upload_ms = 250;
        }else if (strcmp(argv[1], "normal") != 0){
            fprintf(stderr, "Unknown mode: %s\n", argv[1]);
            return 1;
        }
    }
    if (argc > 2){
        if (strcmp(argv[2], "relative") == 0){
            absolute = 0;
        }else if (strcmp(argv[2], "absolute") != 0){
            fprintf(stderr, "Unknown schedule: %s\n", argv[2]);
            return 1;
        }
    }

    printf("RK3576 Gateway 5.4: consumer=%dms/10, schedule=%s\n",
           upload_ms, absolute ? "absolute" : "relative");
    printf("Queue capacity=%u, batch=%u, samples=100, period=10ms\n",
           SAMPLE_QUEUE_CAPACITY, SAMPLE_BATCH_SIZE);
    return gateway_run(upload_ms, absolute);
}
