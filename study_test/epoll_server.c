#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

// 计划让 epoll_wait 每次最多返回 64 个就绪事件，并非限制客户端总数。
#define MAX_EVENTS 64

 int main(void)
 {

     // 创建 IPv4 TCP 套接字。sfd 用于监听，后续 accept 会为每个连接返回新的描述符。
     int sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd == -1) {
        perror("socket");
        return 1;
    }

    // 在 bind 前开启地址复用，减少服务重启时旧连接处于 TIME_WAIT 导致的绑定失败。
    int opt = 1;
    if (setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(sfd);
        return 1;
    }

    // 监听本机所有 IPv4 接口的 8000 端口。htons 和 htonl 分别将 16 位和 32 位值转为网络字节序。
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8000);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    // 将套接字绑定到上面指定的本地地址和端口。
    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(sfd);
        return 1;
    }

    // 进入监听状态。5 是已完成握手、等待 accept 的连接队列长度参数。
    if (listen(sfd, 5) == -1) {
        perror("listen");
        close(sfd);
        return 1;
    }
    printf("TCP 服务端已启动，等待连接（端口 8000）...\n");

  // 这里应调用 epoll_create1(0) 创建 epoll 实例，返回的 epfd 用于管理和等待事件。
  int epfd= epoll_creat1(0);

// 这里只填写事件配置，还需要调用 epoll_ctl 将 sfd 注册到 epfd 中。
struct epoll_event ev={0};
// 对监听套接字而言，EPOLLIN 通常表示有新连接等待 accept，而不是有客户端数据可读。
ev.events=EPOLLIN;
// epoll_wait 返回就绪事件时会带回这个值，方便判断是哪个套接字就绪。
ev.data.fd=sfd;






 }