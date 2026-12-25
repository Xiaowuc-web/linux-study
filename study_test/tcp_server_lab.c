#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h> 
#include <string.h>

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
    if (cfd == -1) {    perror("accept");
        close(sfd);
        return 1;
    }
    

    char cli_ip[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &cli.sin_addr, cli_ip, sizeof(cli_ip))) {
        printf("客户端已连接: %s:%u\n", cli_ip, (unsigned)ntohs(cli.sin_port));
    }

    // 只接收一次，把本次收到的字节全部发回客户端。
    char buf[128];
    ssize_t n = recv(cfd, buf, sizeof(buf), 0);
    int status = 0;
    if (n == -1) {
        perror("recv");
        status = 1;
    } else if (n > 0) {
        printf("收到 %zd 字节: ", n);
        fwrite(buf, 1, n, stdout);
        if (buf[n - 1] != '\n') {
            putchar('\n');
        }

        ssize_t sent = 0;
        while (sent < n) {
            ssize_t count = send(cfd, buf + sent, n - sent, MSG_NOSIGNAL);
            if (count == -1 && errno == EINTR) {
                continue;
            }
            if (count <= 0) {
                perror("send");
                status = 1;
                break;
            }
            sent += count;
        }
    }

    close(cfd);
    close(sfd);
    printf("连接已关闭\n");
    return status;
}
