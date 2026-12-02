
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include "net_common.h"
#include "tcp_common.h"

#define SERVER_IP      "192.168.100.2"   //服务端rk的ip地址，与客户端的ip /24网络段相同
#define SERVER_PORT    8080              //服务端监听的端口号
#define RX_BUF_SIZE    256               //接收缓冲区大小

/**
 * @brief TCP服务端主程序。
 * @param argc 命令行参数数量。
 * @param argv 命令行参数数组。
 * @return 正常结束返回0，初始化失败返回1。
 */
int main(int argc, char *argv[]){
    const char *local_ip = SERVER_IP;

    // 支持命令行指定绑定地址，便于HOST本地测试
    if (argc > 1){
        local_ip = argv[1];
    }

    /* 1. 创建TCP监听Socket */
    /* 1  4   5步骤进行socket bind listen 三个主要步骤*/
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (listen_fd < 0){
        perror("socket");
        return 1;
    }

    /* 2. 设置地址复用选项 设置 Socket 的属性 */
    int reuse = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0){
        perror("setsockopt");
        close(listen_fd);
        return 1;
    }

    /* 3. 配置服务端IP地址和端口 */
    struct sockaddr_in server_addr;//初始化服务端地址结构体

    if (net_make_addr(&server_addr, local_ip, SERVER_PORT) < 0){//端口转化为网络字节序；ip地址转化为二进制
        fprintf(stderr, "Invalid server IP\n");
        close(listen_fd);
        return 1;
    }

    /* 4. 将Socket绑定到指定IP和端口 */
    if (bind(listen_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0){
        perror("bind");
        close(listen_fd);
        return 1;
    }

    /* 5. 将Socket设置为监听状态 */
    if (listen(listen_fd, 5) < 0){
        perror("listen");
        close(listen_fd);
        return 1;
    }

    printf("===== RK3576 TCP SERVER =====\n");
    printf("Listen: %s:%d\n", local_ip, SERVER_PORT);
    printf("Listen FD: %d\n", listen_fd);

    /* 6. 循环等待客户端连接 */
    while (1){
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);

        printf("\nWaiting for client...\n");// 客户端进程没有运行时 等待客户端连接

        // 没有客户端连接时，accept默认阻塞
        int client_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &addr_len);

        if (client_fd < 0){
            if (errno == EINTR){
                continue;
            }

            perror("accept");
            break;
        }

        // 将客户端二进制IP地址转换为字符串
        char client_ip[INET_ADDRSTRLEN] = {0};

        inet_ntop(AF_INET, &client_addr.sin_addr,
                  client_ip, sizeof(client_ip));

        printf("Client connected: %s:%u\n",
               client_ip,
               (unsigned)ntohs(client_addr.sin_port));

        printf("Client FD: %d\n", client_fd);

        /* 7. 与当前客户端持续通信 */
        while (1){
            char rx_buf[RX_BUF_SIZE] = {0};

            ssize_t n = tcp_recv_line(client_fd, rx_buf, sizeof(rx_buf));

            if (n == 0){
                printf("Client disconnected.\n");
                break;
            }

            if (n < 0){
                perror("TCP receive");
                break;
            }

            printf("RX: %s", rx_buf);

            // 回复一条应用层消息
            const char reply[] = "PONG_FROM_RK(SERVER_PORT)----------------\n";
            if (tcp_send_all(client_fd, reply, sizeof(reply) - 1) < 0){
                perror("TCP send");
                break;
            }

            printf("TX: %s", reply);
        }

        /* 8. 关闭当前连接，不关闭监听Socket */
        close(client_fd);
    }
                        //平时只会关闭对应的client_fd  不会关闭listen_fd
    close(listen_fd);// 一般到最外层整个程序结束时才关闭监听Socket

    return 1;
}
