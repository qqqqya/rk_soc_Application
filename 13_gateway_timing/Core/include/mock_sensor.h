#ifndef MOCK_SENSOR_H
#define MOCK_SENSOR_H

#include <stdint.h>
#include "sample_queue.h"

// V2 替换此实现即可接入真实 SPI 角度读取模块。
sample_t mock_sensor_read(uint32_t seq);

#endif
