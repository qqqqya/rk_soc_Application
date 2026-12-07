#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>

#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <poll.h>

#include "protocol.h"


int main(int argc, char *argv[])
{
    const char *device = "/dev/ttyS6";

    if (argc > 1)
        device = argv[1];

    printf("UART device: %s\n", device);

    // 1. 打开串口设备
    int fd = open(device, O_RDWR | O_NOCTTY);

    close(fd);// 关闭串口设备

    return 0;
}