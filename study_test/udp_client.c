#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

int main(void)
{
    int sfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sfd == -1) {
        perror("socket");
        return 1;
    }

    struct timeval timeout = {.tv_sec = 3};
    if (setsockopt(sfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
        perror("setsockopt");
        close(sfd);
        return 1;
    }

    struct sockaddr_in dst = {0};
    dst.sin_family = AF_INET;
    dst.sin_port = htons(9001);
    if (inet_pton(AF_INET, "127.0.0.1", &dst.sin_addr) != 1) {
        fprintf(stderr, "IP 地址转换失败\n");
        close(sfd);
        return 1;
    }

    const char *reply = "DISCOVER";
    if (sendto(sfd, reply, strlen(reply), 0,
               (struct sockaddr *)&dst, sizeof(dst)) == -1) {
        perror("sendto");
        close(sfd);
        return 1;
    }

    char buf[128];
    struct sockaddr_in src = {0};
    socklen_t src_len = sizeof(src);
    ssize_t n = recvfrom(sfd, buf, sizeof(buf) - 1, 0,
                         (struct sockaddr *)&src, &src_len);
    if (n == -1) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            fprintf(stderr, "等待 UDP 回复超时（3 秒）\n");
        } else {
            perror("recvfrom");
        }
        close(sfd);
        return 1;
    }
    buf[n] = '\0';

    char src_ip[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET, &src.sin_addr, src_ip, sizeof(src_ip))) {
        perror("inet_ntop");
        close(sfd);
        return 1;
    }
    printf("收到 %s:%u 回复: %s\n", src_ip, (unsigned)ntohs(src.sin_port), buf);

    close(sfd);
    return 0;
}
