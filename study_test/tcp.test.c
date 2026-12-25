#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>

#define MAX_DATA_LEN 64

int main(void)
{
    int sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd == -1) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    if (setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(sfd);
        return 1;
    }

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8000);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(sfd);
        return 1;
    }
    if (listen(sfd, 5) == -1) {
        perror("listen");
        close(sfd);
        return 1;
    }
    printf("TCP 服务端已启动，等待连接（端口 8000）...\n");

    struct sockaddr_in cli;
    socklen_t cli_len = sizeof(cli);
    int cfd = accept(sfd, (struct sockaddr *)&cli, &cli_len);
    if (cfd == -1) {
        perror("accept");
        close(sfd);
        return 1;
    }

    char cli_ip[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &cli.sin_addr, cli_ip, sizeof(cli_ip))) {
        printf("客户端已连接: %s:%u\n", cli_ip, (unsigned)ntohs(cli.sin_port));
    }

    // 帧格式：[AA 55] [len] [data...] [len 与所有数据字节的异或值]
    uint8_t rx_buf[256];
    size_t rx_len = 0;
    int status = 0;

    while (1) {
        // 保留上次未收完整的帧，从缓冲区末尾继续接收。
        ssize_t n = recv(cfd, rx_buf + rx_len, sizeof(rx_buf) - rx_len, 0);
        if (n == -1 && errno == EINTR) {
            continue;  // 被其他的信号打断
        } else if (n == -1) {
            perror("recv");
            status = 1;
            break;
        }

        if (n == 0) {
            break;  // 客户端正常断开
        }
        rx_len += (size_t)n;

        // 一次 recv 可能收到多帧，逐帧处理。
        while (rx_len >= 2) {
            if (rx_buf[0] != 0xAA || rx_buf[1] != 0x55) {
                // 每次只丢一个字节，避免漏掉 AA AA 55 中的帧头。
                rx_len--;
                memmove(rx_buf, rx_buf + 1, rx_len);
                continue;
            }
            if (rx_len < 3) {
                break;  // 等待长度字节
            }

            uint8_t len = rx_buf[2];
            if (len > MAX_DATA_LEN) {
                rx_len--;
                memmove(rx_buf, rx_buf + 1, rx_len);
                continue;
            }

            size_t frame_len = (size_t)len + 4;
            if (rx_len < frame_len) {
                break;  // 半帧留到下一次 recv
            }

            uint8_t chk = len;
            for (size_t i = 0; i < len; i++) {
                chk ^= rx_buf[3 + i];
            }
            if (chk != rx_buf[3 + len]) {
                // 校验失败，从下一个字节重新找帧头。
                rx_len--;
                memmove(rx_buf, rx_buf + 1, rx_len);
                continue;
            }

            printf("收到合法帧，len=%u, data=", (unsigned)len);
            for (size_t i = 0; i < len; i++) {
                printf("%02X ", (unsigned)rx_buf[3 + i]);
            }
            putchar('\n');

            // send 可能只发出部分数据，循环回发完整帧。
            size_t sent = 0;
            while (sent < frame_len) {
                ssize_t count = send(cfd, rx_buf + sent, frame_len - sent, MSG_NOSIGNAL);
                if (count == -1 && errno == EINTR) {
                    continue;
                }
                if (count <= 0) {
                    perror("send");
                    status = 1;
                    break;
                }
                sent += (size_t)count;
            }
            if (status != 0) {
                break;
            }

            // 移除已处理帧，继续解析剩余数据。
            rx_len -= frame_len;
            if (rx_len > 0) {
                memmove(rx_buf, rx_buf + frame_len, rx_len);
            }
        }
        if (status != 0) {
            break;
        }
    }

    close(cfd);
    close(sfd);
    printf("连接已关闭\n");
    return status;
}
