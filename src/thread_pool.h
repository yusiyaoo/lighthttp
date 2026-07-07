#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <pthread.h>
#include <stddef.h>

/* 任务结构体 */
typedef struct task {
    void (*function)(void *);   /* 任务函数指针 */
    void *arg;                  /* 任务参数 */
    struct task *next;          /* 链表下一节点 */
} task_t;

/* 线程池结构体 */
typedef struct {
    pthread_mutex_t lock;       /* 互斥锁 */
    pthread_cond_t  notify;     /* 条件变量 - 通知工作线程 */
    pthread_t      *threads;    /* 线程数组 */
    task_t         *head;       /* 任务队列头部 */
    task_t         *tail;       /* 任务队列尾部 */
    int             thread_count;   /* 线程数量 */
    int             task_count;     /* 待处理任务数 */
    int             shutdown;       /* 关闭标志 */
    int             started;        /* 已启动线程数 */
} thread_pool_t;

/**
 * 创建线程池
 * @param thread_count  线程数量
 * @return 成功返回线程池指针，失败返回NULL
 */
thread_pool_t *thread_pool_create(int thread_count);

/**
 * 向线程池添加任务
 * @param pool      线程池指针
 * @param function  任务函数
 * @param arg       任务参数
 * @return 成功返回0，失败返回-1
 */
int thread_pool_add_task(thread_pool_t *pool, void (*function)(void *), void *arg);

/**
 * 销毁线程池
 * @param pool  线程池指针
 * @return 成功返回0，失败返回-1
 */
int thread_pool_destroy(thread_pool_t *pool);

/**
 * 获取线程池中待处理任务数
 * @param pool  线程池指针
 * @return 任务数
 */
int thread_pool_task_count(thread_pool_t *pool);

#endif /* THREAD_POOL_H */
