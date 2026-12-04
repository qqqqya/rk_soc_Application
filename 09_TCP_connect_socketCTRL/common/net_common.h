
#ifndef NET_COMMON_H
#define NET_COMMON_H

#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

/**
 * @brief 初始化IPv4网络地址结构体。 端口转化为网络字节序；ip地址转化为二进制  协议族 端口号 ip地址
 * @param addr 保存网络地址的结构体指针。
 * @param ip IPv4字符串，例如192.168.100.2。
 * @param port 端口号，使用主机字节序传入。
 * @return 成功返回0，失败返回-1。
 */
static inline int net_make_addr(struct sockaddr_in *addr, const char *ip, uint16_t port){
    memset(addr, 0, sizeof(*addr));

    // IPv4地址族  6是AF_INET6
    addr->sin_family = AF_INET;

    // 主机字节序转换为网络字节序--小端序转换为big endian
    addr->sin_port = htons(port);

    // 将点分十进制IP字符串转换为二进制网络地址  Presentation to Numeric
    //  ip: 192.168.100.2   buf：网络序numeric
    if (inet_pton(AF_INET, ip, &addr->sin_addr) != 1){
        return -1;
    }

    return 0;
}



#endif
