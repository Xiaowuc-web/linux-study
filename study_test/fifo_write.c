#include <stdio.h>
#include <string.h>     // strlen
#include <fcntl.h>      // open, O_WRONLY
#include <unistd.h>     // write, close
#include <errno.h>      // errno, EEXIST
#include <sys/stat.h>   // mkfifo

#define FIFO_PATH "/tmp/my_fifo"

int main( void )
{
        if (mkfifo(FIFO_PATH, 0666) == -1 && errno != EEXIST) 
    { 
        perror(mkfifo)
        return 1;
    }
      printf("等待接收端打开...\n");

      int fd=open("FIFO_PATH", O_WRONLY);
          if (fd == -1)
    {
        // 创建子进程失败，关闭已经打开的两个管道端口。
         perror("open");
        return 1;
    }
         const char *msg = "jjttq";
        if (write(fd, msg, strlen(msg)) == -1)
        {
            perror("write");
            close(fd[1]);
            wait(NULL);
            return 1;
        }
        printf("[父进程] 已发送: %s\n", msg);
     printf("已发送: %s\n", msg);

    close(fd);
    return 0;
}