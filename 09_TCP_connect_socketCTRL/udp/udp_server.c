
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include "net_common.h"

#define SERVER_IP      "192.168.100.2"  
#define SERVER_PORT    8081 //udp服务端端口
#define RX_BUF_SIZE    256

/**
 * @brief UDP服务端。
 * @param argc 命令行参数数量。
 * @param argv 命令行参数数组。
 * @return 初始化失败返回1。
 */
int main(int argc, char *argv[]){
    const char *local_ip = SERVER_IP;

    if (argc > 1){
        local_ip = argv[1];
    }

    /* 1. 创建UDP Socket */
    int fd = socket(AF_INET, SOCK_DGRAM, 0);//datagram socket数据报 套接字

    if (fd < 0){
        perror("socket");
        return 1;
    }

    /* 2. 配置服务端IP与端口 */
    struct sockaddr_in server_addr;
    if (net_make_addr(&server_addr, local_ip, SERVER_PORT) < 0){//端口转化为网络字节序；ip地址转化为二进制
        fprintf(stderr, "Invalid server IP\n");
        close(fd);
        return 1;
    }

    /* 3. 绑定本地IP地址和端口 */
    if (bind(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0){
        perror("bind");
        close(fd);
        return 1;
    }
            //udp 无需监听listen() 和 accept()，本次实验的 Client 也不需要 connect()。
    printf("===== RK3576 UDP SERVER =====\n");
    printf("Bind: %s:%d\n", local_ip, SERVER_PORT);
    printf("Socket FD: %d\n", fd);

    /* 4. 持续接收UDP数据报 */
    while (1){
        char rx_buf[RX_BUF_SIZE] = {0};

        // 保存发送者的网络地址
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);

        printf("\nWaiting for UDP datagram...\n");

        // 接收一条数据报，同时获取发送者IP和端口
        ssize_t n = recvfrom(
            fd,
            rx_buf,
            sizeof(rx_buf) - 1,
            0,
            (struct sockaddr *)&client_addr,//同时获取发送者IP和端口
            &addr_len
        );//最后两个参数用于获取发送者地址。

        if (n < 0){
            if (errno == EINTR){
                continue;
            }
            perror("recvfrom");
            break;
        }

        // 为文本数据添加字符串结束符
        rx_buf[n] = '\0';

        char client_ip[INET_ADDRSTRLEN] = {0};

        inet_ntop(AF_INET, &client_addr.sin_addr,
                  client_ip, sizeof(client_ip));//network to host将二进制IP地址转换为字符串

        printf("From: %s:%u\n",
               client_ip,
               (unsigned)ntohs(client_addr.sin_port));

        printf("RX: %s\n", rx_buf);
        printf("RX length: %zd bytes\n", n);

        /* 5. 向本次数据报的发送者回复 */
        const char reply[] = "UDP_PONG_FROM_RK";
        ssize_t sent = sendto(
            fd,
            reply,
            sizeof(reply) - 1,
            0,
            (struct sockaddr *)&client_addr,
            addr_len
        );
            /** sendto 多了目标地址 不同于tcp中的connect（udp没有连接概念）之后内核就知道要发送给谁*/

        if (sent != (ssize_t)(sizeof(reply) - 1)){
            perror("sendto");
            continue;
        }

        printf("TX: %s\n", reply);
    }//while (1) 循环持续接收UDP数据报

    close(fd);

    return 1;
}
