
#ifndef TCP_COMMON_H
#define TCP_COMMON_H

#include <stddef.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>

/**
 * @brief 完整发送指定长度的TCP数据。
 * @param fd 已建立连接的Socket文件描述符。
 * @param data 待发送数据。
 * @param len 待发送字节数。
 * @return 成功返回0，失败返回-1。
 */
static inline int tcp_send_all(int fd, const void *data, size_t len){
    const char *buf = data;
    size_t sent = 0;

    while (sent < len){
        // MSG_NOSIGNAL避免对端断开时因SIGPIPE终止进程
        ssize_t n = send(fd, buf + sent, len - sent, MSG_NOSIGNAL);
        // ssize_t n = send(fd, buf + sent, len - sent, 0);

        if (n > 0){
            sent += (size_t)n;// 更新++sent  累计已发送字节数
        }else if (n < 0 && errno == EINTR){
            // 被信号中断，继续发送
            continue;
        }else{
            return -1;
        }
    }

    return 0;
}

/**
 * @brief 从TCP字节流读取一条以换行符结束的消息。
 * @param fd 已连接的Socket。
 * @param buf 消息接收缓冲区。
 * @param capacity 缓冲区总大小。
 * @return 大于0：完整消息长度；
 *         等于0：对端正常关闭，且没有剩余消息；
 *         小于0：接收失败或消息不完整。
 *
 * @note 本函数采用逐字节读取，方便教学。
 *       正式高吞吐量工程应采用块读取及接收缓冲区。
 */
static inline ssize_t tcp_recv_line(int fd, char *buf, size_t capacity){
    size_t received = 0;

    if (capacity < 2){
        errno = EINVAL;
        return -1;
    }

    while (received < capacity - 1){
        char byte;
        // 逐字节接收数据到buf
        ssize_t n = recv(fd, &byte, 1, 0);
        if (n > 0){
            buf[received++] = byte;

            // 遇到换行符，说明收到完整应用层消息
            if (byte == '\n'){
                buf[received] = '\0';       // buf array的最后一个字节设置为结束符\0
                return (ssize_t)received;   // 返回已接收字节数
            }
        }else if (n == 0){
            // TCP对端正常关闭发送方向
            buf[received] = '\0';

            if (received == 0){
                return 0;// 对端正常关闭，且没有剩余消息  recv函数返回0
            }

            // 收到了部分数据，但没有收到完整消息
            errno = EPROTO;
            return -1;

        }else if (errno == EINTR){
            continue;

        }else{
            return -1;
        }
    }
    // 超出缓冲区容量，拒绝这条过长消息
    errno = EMSGSIZE;
    return -1;
}

#endif
