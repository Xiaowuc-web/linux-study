#include <stdio.h>
#include <string.h>     // strlen：计算字符串的字节数
#include <unistd.h>     // pipe、fork、read、write、close、_exit
#include <sys/wait.h>   // wait：等待子进程结束

int main(void)
{
    // 先创建管道，再调用 fork，让父子进程都能访问同一条管道。
    // fd[0] 是读端，fd[1] 是写端，数据从写端流向读端。
    int fd[2];
    if (pipe(fd) == -1)
    {
        perror("pipe");
        return 1;
    }

    // fork 成功时，子进程得到 0，父进程得到子进程的进程号。
    pid_t pid = fork();
    if (pid < 0)
    {
        // 创建子进程失败，关闭已经打开的两个管道端口。
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return 1;
    }
    else if (pid == 0)
    {
        // 子进程只读。若保留自己的写端，即使父进程写完关闭，也读不到文件结束标志。
        close(fd[1]);

        char buf[64];
        ssize_t n;

        // 每次最多读 63 字节，给字符串结束符留 1 字节。
        // 管道暂时为空且写端仍打开时，read 会等待数据。
        while ((n = read(fd[0], buf, sizeof(buf) - 1)) > 0)
        {
            // read 返回实际读到的字节数，不会自动补 '\0'。
            buf[n] = '\0';
            printf("[子进程] 收到 %zd 字节: %s\n", n, buf);
        }

        // n 为 -1 表示读取失败。n 为 0 表示所有写端都已关闭，数据也已读完。
        if (n == -1)
        {
            perror("read");
            close(fd[0]);
            _exit(1);
        }

        close(fd[0]);
        // _exit 不会刷新标准输出缓冲区，所以先把 printf 的内容输出。
        fflush(stdout);
        _exit(0);
    }
    else
    {
        // 父进程只写，关闭自己持有的读端。
        close(fd[0]);

        // strlen("jjttq") 为 5，发送全部 5 个字节，不包含末尾的 '\0'。
        const char *msg = "jjttq";
        if (write(fd[1], msg, strlen(msg)) == -1)
        {
            perror("write");
            close(fd[1]);
            wait(NULL);
            return 1;
        }
        printf("[父进程] 已发送: %s\n", msg);

        // 必须先关闭写端，再等待子进程。否则子进程会一直等数据，父进程也会一直等它退出。
        close(fd[1]);

        // 回收子进程，并检查它是否正常退出且退出码为 0。
        int status;
        if (wait(&status) == -1)
        {
            perror("wait");
            return 1;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        {
            return 1;
        }
    }

    return 0;
}
