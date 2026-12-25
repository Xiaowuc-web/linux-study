#include <stdio.h>
#include <pthread.h>
#include <unistd.h>   // sleep

void *usart_worker(void *arg)
{
    (void)arg;

    for (int i = 1; i <= 4; i++)
    {
        printf("[UART 线程] 第 %d 次读取串口数据...\n", i);
        sleep(i);
    }

    printf("[UART 线程] 任务完成，退出\n");
    return NULL;
}

void *net_worker(void *arg)
{
    (void)arg;

    for (int i = 1; i <= 2; i++)
    {
        printf("    [NET 线程] 第 %d 次向服务器发送心跳...\n", i);
        sleep(2); // 模拟每 2 秒发一次心跳
    }

    printf("    [NET 线程] 任务完成，退出\n");
    return NULL;
}

int main(void)
{
    pthread_t t_usart, t_net;

    if (pthread_create(&t_usart, NULL, usart_worker, NULL) != 0)
    {
        fprintf(stderr, "创建 UART 线程失败\n");
        return 1;
    }

    if (pthread_create(&t_net, NULL, net_worker, NULL) != 0)
    {
        fprintf(stderr, "创建  net 线程失败\n");
        return 1;
    }

    printf("[主线程] 两个线程已启动，等待它们结束...\n");
    pthread_join(t_usart, NULL);
    pthread_join(t_net, NULL);
}