#include <stdio.h>
#include <unistd.h>     // fork, execlp, _exit
#include <sys/wait.h>   // waitpid, WIFEXITED, WEXITSTATUS

int main(void)
{
    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
        return 1;
    }
    else if (pid == 0)
    {
        execlp("ls", "ls", "-l", (char *)NULL);
        perror("execlp");
        _exit(1);
    }

    int status = 0;
    if (waitpid(pid, &status, 0) == -1)
    {
        perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status))
    {
        printf("子进程 %d 正常退出，退出码 = %d\n", pid, WEXITSTATUS(status));
    }
    return 0;
}
