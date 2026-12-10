#define _POSIX_C_SOURCE 200809L
#include "mock_sensor.h"
#include <time.h>

/** @brief 生成模拟传感器数据，用 seq 作为可观测的样本序号。 */
sample_t mock_sensor_read(uint32_t seq){
    struct timespec ts = {0};
    clock_gettime(CLOCK_MONOTONIC, &ts);

    sample_t sample = {
        .seq = seq,
        .time_ns = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec,
        .angle_deg = (double)((seq * 23U) % 16384U) * 360.0 / 16384.0,
        .rpm = 100.0 + (double)(seq % 7U)
    };
    return sample;
}
