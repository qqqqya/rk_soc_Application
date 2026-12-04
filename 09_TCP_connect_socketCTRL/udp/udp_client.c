
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <poll.h>

#include "net_common.h"

#define SERVER_IP      "192.168.100.2"
#define SERVER_PORT    8081
#define RX_BUF_SIZE    256
#define RX_TIMEOUT_MS  2000

/**
 * @brief UDP客户端，发送请求并等待回复。
 * @param argc 命令行参数数量。
 * @param argv 命令行参数数组。
 * @return 正常通信返回0，失败返回1。
 */
int main(int argc, char *argv[]){
    const char *server_ip = SERVER_IP;

    if (argc > 1){
        server_ip = argv[1];
    }

    /* 1. 创建UDP Socket */
    int fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (fd < 0){
        perror("socket");
        return 1;
    }

    /* 2. 配置目标地址 */
    struct sockaddr_in server_addr;
    if (net_make_addr(&server_addr, server_ip, SERVER_PORT) < 0){
        fprintf(stderr, "Invalid server IP\n");
        close(fd);
        return 1;
    }

    printf("===== HOST UDP CLIENT =====\n");
    printf("Target: %s:%d\n", server_ip, SERVER_PORT);

    /* 3. 发送一条UDP数据报 */
    const char tx[] = "UDP_PING_FROM_HOST(ubuntu*******)\n";
        /*sendto 多了目标地址 不同于tcp中的connect（udp没有连接概念）之后内核就知道要发送给谁*/
    for (int i = 0; i < 3; i++){
    ssize_t sent = sendto(
        fd,
        tx,
        sizeof(tx) - 1,
        0,
        (struct sockaddr *)&server_addr,
        sizeof(server_addr)
    );
    if (sent != (ssize_t)(sizeof(tx) - 1)){
        perror("sendto");
        close(fd);
        return 1;
    }
}



    printf("TX: %s\n", tx);

    /* 4. 等待Socket出现可读事件 */
    struct pollfd pfd = {
        .fd = fd,
        .events = POLLIN
    };
    int ret = poll(&pfd, 1, RX_TIMEOUT_MS);//2000ms等待可读事件发生

    if (ret == 0){
        printf("RX timeout!\n");
        close(fd);
        return 1;
    }
    if (ret < 0){
        perror("poll");
        close(fd);
        return 1;
    }
    if (!(pfd.revents & POLLIN)){//其他事件
        fprintf(stderr, "Unexpected socket event: 0x%X\n",
                (unsigned)pfd.revents);
        close(fd);
        return 1;
    }

    /* 5. 接收服务端回复 */
    char rx_buf[RX_BUF_SIZE] = {0};

    struct sockaddr_in peer_addr;
    socklen_t addr_len = sizeof(peer_addr);
    for (int i = 0; i < 3; i++){
    ssize_t n = recvfrom(
        fd,
        rx_buf,
        sizeof(rx_buf) - 1,
        0,
        (struct sockaddr *)&peer_addr,//获取到的地址结构体  获取发送者serverIP和端口
        &addr_len
    );

    if (n < 0){
        perror("recvfrom");
        close(fd);
        return 1;
    }
   
    // 检查回复是否来自预期服务端地址
    if (peer_addr.sin_addr.s_addr != server_addr.sin_addr.s_addr ||
        peer_addr.sin_port != server_addr.sin_port){
        fprintf(stderr, "Unexpected UDP sender.\n");
        close(fd);
        return 1;
    }

    rx_buf[n] = '\0';
    }
    printf("RX: %s\n", rx_buf);
    printf("UDP communication finished.\n");

    /* 6. 释放Socket */
    close(fd);

    return 0;
}
