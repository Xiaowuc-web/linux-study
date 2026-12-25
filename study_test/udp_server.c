#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void)
{
    int sfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sfd == -1) {
        perror("socket");
        return 1;
    }

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9001);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(sfd);
        return 1;
    }

    printf("UDP 服务端已启动，等待数据（端口 9001）...\n");
    char buf[128];
    struct sockaddr_in cli = {0};
    socklen_t cli_len = sizeof(cli);
    ssize_t n = recvfrom(sfd, buf, sizeof(buf) - 1, 0,
                         (struct sockaddr *)&cli, &cli_len);
    if (n == -1) {
        perror("recvfrom");
        close(sfd);
        return 1;
    }
    buf[n] = '\0';

    char cli_ip[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &cli.sin_addr, cli_ip, sizeof(cli_ip))) {
        printf("收到 %s:%u 的 %zd 字节: %s\n", cli_ip,
               (unsigned)ntohs(cli.sin_port), n, buf);
    }

    const char *reply = "DEVICE_HERE";
    if (sendto(sfd, reply, strlen(reply), 0,
               (struct sockaddr *)&cli, cli_len) == -1) {
        perror("sendto");
        close(sfd);
        return 1;
    }
    close(sfd);
    return 0;
}
