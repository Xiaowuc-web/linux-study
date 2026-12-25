#define _GNU_SOURCE  // Linux 的 accept4 需要这个宏来启用函数声明
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_EVENTS 64   // epoll_wait 一次最多返回的就绪事件数
#define MAX_CLIENTS 128 // 本程序为客户端预留的槽位数，与 MAX_EVENTS 无关

// 每个连接独立保存回显进度，避免慢客户端阻塞其他连接。
struct client {
    int fd;          // -1 表示槽位空闲
    char buf[4096];  // TCP 是字节流，一次 recv 不一定对应一次 send
    size_t len;      // 本次收到的字节数
    size_t sent;     // 其中已经回发的字节数
};

// ADD 注册新连接，MOD 修改关注的事件。内核会在事件就绪时原样返回 data.ptr。
static int watch_client(int epfd, int op, struct client *c, unsigned int events)
{
    struct epoll_event ev = {.events = events, .data.ptr = c};
    if (epoll_ctl(epfd, op, c->fd, &ev) == -1) {
        perror("epoll_ctl client");
        return -1;
    }
    return 0;
}

static int accept_client(int epfd, int sfd, struct client clients[])
{
    // Linux 上新连接不会自动继承监听套接字的非阻塞属性，因此显式指定 SOCK_NONBLOCK。
    int cfd = accept4(sfd, NULL, NULL, SOCK_NONBLOCK);
    if (cfd == -1) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK ||
            errno == ECONNABORTED) {
            return 0; // 暂时没有可接收的连接，回到事件循环
        }
        perror("accept4");
        return -1;
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].fd == -1) {
            struct client *c = &clients[i];
            c->fd = cfd;
            c->len = c->sent = 0;
            if (watch_client(epfd, EPOLL_CTL_ADD, c, EPOLLIN) == -1) {
                close(cfd);
                c->fd = -1;
                return 0;
            }
            printf("新客户端接入：fd=%d\n", cfd);
            return 0;
        }
    }
    fprintf(stderr, "客户端已满，拒绝 fd=%d\n", cfd);
    close(cfd);
    return 0;
}

// 返回 0 表示继续监听，返回 -1 表示连接结束或出错，需要关闭。
static int handle_client(int epfd, struct client *c, unsigned int events)
{
    if (events & EPOLLERR) {
        return -1;
    }

    if (c->sent == c->len) {
        // 即使收到 EPOLLHUP，接收缓冲区也可能还有数据，先尝试读完。
        ssize_t n = recv(c->fd, c->buf, sizeof(c->buf), 0);
        if (n == 0) {
            return -1; // 对端已关闭发送方向，且之前的数据已读完
        }
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                return 0;
            }
            perror("recv");
            return -1;
        }
        c->len = (size_t)n;
        c->sent = 0;
        // 先回发这一块，再读下一块，防止覆盖尚未发送的数据。
        return watch_client(epfd, EPOLL_CTL_MOD, c, EPOLLOUT);
    }

    // send 可能只发送一部分，下次从 sent 处继续。MSG_NOSIGNAL 防止对端断开时
    // SIGPIPE 信号终止整个服务器，此时通过 send 的返回值处理错误。
    ssize_t n = send(c->fd, c->buf + c->sent, c->len - c->sent, MSG_NOSIGNAL);
    if (n < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
            return 0;
        }
        perror("send");
        return -1;
    }
    if (n == 0) {
        return -1;
    }
    c->sent += (size_t)n;
    if (c->sent == c->len) {
        // 套接字通常可写。发完就取消 EPOLLOUT，避免 epoll_wait 不断立即返回。
        return watch_client(epfd, EPOLL_CTL_MOD, c, EPOLLIN);
    }
    return 0;
}

int main(void)
{
    // 1. 创建非阻塞 IPv4 TCP 监听套接字，避免 accept4 卡住整个事件循环。
    int sfd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (sfd == -1) {
        perror("socket");
        return 1;
    }

    // 在 bind 前开启地址复用，方便服务重启后重新绑定端口。
    int opt = 1;
    if (setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(sfd);
        return 1;
    }

    // 2. 绑定本机所有 IPv4 接口的 8000 端口，端口和地址都使用网络字节序。
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8000);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(sfd);
        return 1;
    }
    // 5 是等待 accept 的已建立连接队列长度参数，不是在线客户端上限。
    if (listen(sfd, 5) == -1) {
        perror("listen");
        close(sfd);
        return 1;
    }

    // 3. 创建 epoll 实例并注册监听套接字。用 NULL 区分监听事件和客户端事件。
    int epfd = epoll_create1(0);
    if (epfd == -1) {
        perror("epoll_create1");
        close(sfd);
        return 1;
    }
    struct epoll_event ev = {.events = EPOLLIN, .data.ptr = NULL};
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, sfd, &ev) == -1) {
        perror("epoll_ctl listen");
        close(epfd);
        close(sfd);
        return 1;
    }

    // 固定数组保证每个槽位的地址不变，epoll 返回的指针始终指向对应槽位。
    static struct client clients[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
    }
    struct epoll_event ready[MAX_EVENTS];
    printf("TCP 回显服务端已启动，端口 8000，最多 %d 个客户端\n", MAX_CLIENTS);

    // 4. 默认使用水平触发（LT）：只要仍有连接或数据可处理，下次等待还会收到通知。
    // 因此每轮每个就绪描述符只处理一次，让其他客户端也有机会得到服务。
    while (1) {
        int count = epoll_wait(epfd, ready, MAX_EVENTS, -1); // -1 表示一直等到有事件
        if (count == -1) {
            if (errno == EINTR) {
                continue; // 被信号打断，重新等待
            }
            perror("epoll_wait");
            break;
        }
        for (int i = 0; i < count; i++) {
            struct client *c = ready[i].data.ptr;
            unsigned int events = ready[i].events;
            if (c == NULL) {
                // 监听套接字可读意味着有新连接，而不是收到客户端发来的消息。
                if (events & (EPOLLERR | EPOLLHUP)) {
                    fprintf(stderr, "监听套接字异常\n");
                    goto cleanup;
                }
                if (accept_client(epfd, sfd, clients) == -1) {
                    goto cleanup;
                }
            } else if (handle_client(epfd, c, events) == -1) {
                printf("客户端断开：fd=%d\n", c->fd);
                // 本程序没有复制套接字描述符，close 会同时将它从 epoll 中移除。
                close(c->fd);
                c->fd = -1;
            }
        }
    }

cleanup:
    // 5. 监听或事件循环出现不可恢复的错误时，统一释放资源。
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].fd != -1) {
            close(clients[i].fd);
        }
    }
    close(epfd);
    close(sfd);
    return 1;
}
