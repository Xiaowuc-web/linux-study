#include <stdio.h>
#include <pthread.h>
#include <unistd.h>   // sleep

pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

int data = 0;                                     
int has_data = 0;    
 


// 等待方（消费者）
void *consumer(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&mtx);
    while (!has_data)
    {
        printf("[消费者] 没数据，解锁睡觉...\n");
        pthread_cond_wait(&cond, &mtx);
    }
    printf("[消费者] 被叫醒！收到 data = %d\n", data);
    has_data = 0;
    pthread_mutex_unlock(&mtx);
    return NULL;
}

// 通知方（生产者）
void *producer(void *arg)
{
    (void)arg;
    sleep(2);
    pthread_mutex_lock(&mtx);
    data = 10;
    has_data = 1;

    printf("[生产者] 已写入 data = %d，按门铃叫醒！\n", data);
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&mtx);
    return NULL;
}


int main(void) 
{
    pthread_t t_cons, t_prod;
    if (pthread_create(&t_cons, NULL, consumer, NULL) != 0)
    {
        fprintf(stderr, "创建消费者线程失败\n");
        return 1;
    }
    if (pthread_create(&t_prod, NULL, producer, NULL) != 0)
    {
        fprintf(stderr, "创建生产者线程失败\n");
        return 1;
    }~

    pthread_join(t_cons, NULL);
    pthread_join(t_prod, NULL);
     
    pthread_cond_destroy(&cond);
    pthread_mutex_destroy(&mtx);
    return 0;
}
