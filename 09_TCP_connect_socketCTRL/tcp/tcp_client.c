
#include <stdio.h>
#include <unistd.h>

#include "net_common.h"
#include "tcp_common.h"

#include "spi.h"//delay_us
#define SERVER_IP      "192.168.100.2"
#define SERVER_PORT    8080
#define RX_BUF_SIZE    256

/**
 * @brief TCP客户端主程序。
 * @param argc 命令行参数数量。
 * @param argv 命令行参数数组。
 * @return 正常结束返回0，失败返回1。
 */
int main(int argc, char *argv[]){
    const char *server_ip = SERVER_IP;

    if (argc > 1){
        server_ip = argv[1];
    }

    /* 1. 创建TCP Socket */
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd < 0){
        perror("socket");
        return 1;
    }

    /* 2. 设置目标服务端地址 */
    struct sockaddr_in server_addr;
    if (net_make_addr(&server_addr, server_ip, SERVER_PORT) < 0){//端口转化为网络字节序；ip地址转化为二进制
        fprintf(stderr, "Invalid server IP\n");
        close(fd);
        return 1;
    }

    printf("===== HOST TCP CLIENT =====\n");
    printf("Connecting to %s:%d...\n", server_ip, SERVER_PORT);

    /* 3. 建立TCP连接 */
    if (connect(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0){
        perror("connect");
        close(fd);
        return 1;
    }

    printf("Connected. FD=%d\n", fd);

    /* 4. 发送请求 */
    const char tx[] = "PING_FROM_HOST(ubuntu****)\n";
        for(int i=0;i<5;i++){
        if (tcp_send_all(fd, tx, sizeof(tx) - 1) < 0){
            perror("TCP send");
            close(fd);
            return 1;
        }
        // delay_us(1000000);//1s
    }

    printf("TX: %s", tx);

    /* 5. 等待服务端响应 */
    char rx_buf[RX_BUF_SIZE] = {0};
    for(int i=0;i<5;i++){
    ssize_t n = tcp_recv_line(fd, rx_buf, sizeof(rx_buf));

    if (n <= 0){
        if (n < 0){
            perror("TCP receive");
        }else{
            fprintf(stderr, "Server disconnected.\n");
        }

        close(fd);
        return 1;
    }
    }

    printf("RX: %s", rx_buf);

    /* 6. 关闭连接 */
    close(fd);

    printf("TCP communication finished.\n");

    return 0;
}
