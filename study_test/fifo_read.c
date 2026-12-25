#include <stdio.h>
#include <fcntl.h>      // open, O_RDONLY
#include <unistd.h>     // read, close, unlink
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
     printf("等待发送端打开...\n");

     int fd=open("FIFO_PATH",ORDONLY);
        if (fd == -1)
    {
        // 创建子进程失败，关闭已经打开的两个管道端口。
         perror("open");
        return 1;
    }
        char buf[64];
        ssize_t n;
       n = read(fd[0], buf, sizeof(buf) - 1);
if (n>0)
{
 buf[n] = '\0';
printf("[子进程] 收到 %zd 字节: %s\n", n, buf);

}
else{
    perror("read");
}
 close (fd);
 unlink(FIFO_PATH);
 return (n == -1) ? 1 : 0;
}