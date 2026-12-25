#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

/* 协议规定一问一答，不主动推送；每行以 LF 结束。 */
static bool exchange(int fd, const char *req, char *resp, size_t cap) {
    size_t left = strlen(req);
    while (left > 0) {
        ssize_t n = send(fd, req, left, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            if (n < 0) perror("send");
            else fprintf(stderr, "发送失败\n");
            return false;
        }
        req += n;
        left -= (size_t)n;
    }
    size_t len = 0;
    while (len + 1 < cap) {
        ssize_t n = recv(fd, resp + len, cap - 1 - len, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            if (n < 0) perror("recv");
            else fprintf(stderr, "开发板已断开连接\n");
            return false;
        }
        len += (size_t)n;
        if (resp[len - 1] == '\n') {
            resp[len] = '\0';
            return true;
        }
    }
    fprintf(stderr, "开发板响应太长\n");
    return false;
}

static int monitor(int fd) {
    bool first = true;
    unsigned long long previous_keys = 0;
    for (;;) {
        char resp[1024];
        int temp, humidity, limit, muted, local, manual_pwm, end = 0;
        unsigned long long keys;
        if (!exchange(fd, "{\"cmd\":\"read_inputs\"}\n", resp, sizeof resp))
            return 1;
        /* 模拟器发送固定格式的紧凑 JSON，温湿度、阈值以十分之一为单位。 */
        if (sscanf(resp, "{\"ok\":true,\"data\":{\"inputs\":[%d,%d,%d,%llu,%d,%d,%d]}}%n",
                   &temp, &humidity, &limit, &keys, &muted, &local, &manual_pwm, &end) != 7 ||
            !end || strcmp(resp + end, "\n") != 0 || temp < -200 || temp > 800 ||
            humidity < 0 || humidity > 1000 || limit < -200 || limit > 800 ||
            (muted != 0 && muted != 1) || (local != 0 && local != 1) ||
            manual_pwm < -1 || manual_pwm > 100) {
            fprintf(stderr, "无法解析开发板输入: %s", resp);
            return 1;
        }

        bool pressed = !first && keys != previous_keys;
        first = false;
        previous_keys = keys;
        printf("温度 %.1f°C | 湿度 %.1f%% | 阈值 %.1f°C",
               temp / 10.0, humidity / 10.0, limit / 10.0);
        if (local) {
            puts(" | 本地闭环：只读");
        } else {
            bool hot = temp > limit;
            bool silence = hot && (pressed || muted);
            bool alarm = hot && !silence;
            const char *state = alarm ? "HOT" : silence ? "MUTE" : "OK";
            int auto_pwm = temp <= 200 ? 0 : temp >= 400 ? 100 : (temp - 200) / 2;
            int shown_pwm = manual_pwm < 0 ? auto_pwm : manual_pwm;
            char req[256];
            int n = snprintf(req, sizeof req,
                "{\"cmd\":\"drive\",\"alarm\":%s,\"silenced\":%s,\"pwm\":%d,"
                "\"oled\":\"%4.1fC %5.1f%%\\nFAN %3d%% %s\",\"record\":true}\n",
                alarm ? "true" : "false", silence ? "true" : "false", auto_pwm,
                temp / 10.0, humidity / 10.0, shown_pwm, state);
            if (n < 0 || (size_t)n >= sizeof req) {
                fprintf(stderr, "无法生成控制命令\n");
                return 1;
            }
            if (!exchange(fd, req, resp, sizeof resp)) return 1;
            int actual_pwm;
            end = 0;
            if (sscanf(resp, "{\"ok\":true,\"data\":{\"pwm\":%d}}%n", &actual_pwm, &end) == 1 &&
                end && strcmp(resp + end, "\n") == 0) {
                printf(" | 风扇 %d%% | %s\n", actual_pwm, state);
            } else {
                printf(" | 控制未确认: %s", resp);
            }
        }
        fflush(stdout);
        sleep(1);
    }
}

int main(int argc, char **argv) {
    long port = 9000;
    if (argc == 2) {
        char *end;
        port = strtol(argv[1], &end, 10);
        if (*end != '\0') port = 0;
    }
    if (argc > 2 || port < 1 || port > 65535) {
        fprintf(stderr, "用法: %s [端口]\n", argv[0]);
        return 2;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {~
        perror("socket");
        return 1;
    }
    struct timeval timeout = {.tv_sec = 3};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) < 0 ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) < 0) {
        perror("setsockopt");
        close(fd);
        return 1;
    }
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons((unsigned short)port),
                               .sin_addr = {.s_addr = htonl(INADDR_LOOPBACK)}};
    if (connect(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        if (errno == EINPROGRESS) fprintf(stderr, "连接开发板超时\n");
        else perror("connect");
        close(fd);
        return 1;
    }

    printf("已连接开发板 127.0.0.1:%ld，按 Ctrl+C 停止。\n", port);
    fflush(stdout);
    int result = monitor(fd);
    close(fd);
    return result;
}
