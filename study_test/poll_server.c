#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_CLIENTS 8
#define NFDS (1 + MAX_CLIENTS)  // 0 号位放监听 sfd，其余放客户端 cfd

// 每个客户端独立保存尚未发完的数据。
struct pending_data {
    char buf[128];
    size_t len;
    size_t sent;
};

int main(void)
{
    int sfd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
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

    struct pollfd fds[NFDS] = {0};
    struct pending_data pending[NFDS] = {0};
    for (int i = 0; i < NFDS; i++) {
        fds[i].fd = -1;
    }
    fds[0].fd = sfd;
    fds[0].events = POLLIN;
    printf("TCP 服务端已启动，端口 8000，最多 %d 个客户端\n", MAX_CLIENTS);

    while (1) {
        int ret = poll(fds, NFDS, 5000);
        if (ret == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }
        if (ret == 0) {
            printf("5 秒无事件\n");
            continue;
        }
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "监听套接字异常，revents=%#x\n", (unsigned)fds[0].revents);
            break;
        }

        // 先处理已有客户端，本轮刚释放的槽位可以立即复用。
        for (int k = 1; k < NFDS; k++) {
            short re = fds[k].revents;
            if (fds[k].fd == -1 || re == 0) {
                continue;
            }

            struct pending_data *data = &pending[k];
            if (re & (POLLERR | POLLNVAL)) {
                fprintf(stderr, "[槽位 %d] 套接字异常，revents=%#x\n", k, (unsigned)re);
            } else if (fds[k].events == POLLIN && (re & (POLLIN | POLLHUP))) {
                ssize_t n = recv(fds[k].fd, data->buf, sizeof(data->buf), MSG_DONTWAIT);
                if (n > 0) {
                    data->len = (size_t)n;
                    data->sent = 0;
                    printf("[槽位 %d, fd=%d] 收到 %zd 字节: ", k, fds[k].fd, n);
                    fwrite(data->buf, 1, data->len, stdout);
                    putchar('\n');
                    // 发完这一块再接收，避免覆盖尚未回发的数据。
                    fds[k].events = POLLOUT;
                    continue;
                }
                if (n == -1) {
                    if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                        continue;
                    }
                    perror("recv");
                }
                // n == 0 表示对端正常关闭了发送方向。
            } else if (re & POLLOUT) {
                ssize_t n = send(fds[k].fd, data->buf + data->sent,
                                 data->len - data->sent, MSG_NOSIGNAL | MSG_DONTWAIT);
                if (n > 0) {
                    data->sent += (size_t)n;
                    if (data->sent == data->len) {
                        fds[k].events = POLLIN;
                    }
                    continue;
                }
                if (n == -1) {
                    if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                        continue;
                    }
                    perror("send");
                }
            }

            printf("[槽位 %d, fd=%d] 已断开\n", k, fds[k].fd);
            if (!(re & POLLNVAL)) {
                close(fds[k].fd);
            }
            fds[k] = (struct pollfd){.fd = -1};
        }

        if (fds[0].revents & POLLIN) {
            struct sockaddr_in cli;
            socklen_t cli_len = sizeof(cli);
            int cfd = accept(sfd, (struct sockaddr *)&cli, &cli_len);
            if (cfd == -1) {
                if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK ||
                    errno == ECONNABORTED) {
                    continue;
                }
                perror("accept");
                break;
            }

            int j;
            for (j = 1; j < NFDS; j++) {
                if (fds[j].fd == -1) {
                    fds[j] = (struct pollfd){.fd = cfd, .events = POLLIN};
                    printf("新客户端接入: fd=%d (槽位 %d)\n", cfd, j);
                    break;
                }
            }
            if (j == NFDS) {
                printf("客户端已满，拒绝 fd=%d\n", cfd);
                close(cfd);
            }
        }
    }

    // 只有监听或轮询失败时才会退出主循环。
    for (int i = 0; i < NFDS; i++) {
        if (fds[i].fd != -1) {
            close(fds[i].fd);
        }
    }
    return 1;
}
