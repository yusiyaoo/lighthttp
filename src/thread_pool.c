#include <stdlib.h>
#include <stdio.h>
#include "thread_pool.h"

/**
 * 工作线程函数 - 不断从任务队列取任务执行
 */
static void *thread_pool_worker(void *arg) {
    thread_pool_t *pool = (thread_pool_t *)arg;
    task_t *task;

    while (1) {
        pthread_mutex_lock(&(pool->lock));

        /* 等待任务或关闭信号 */
        while (pool->task_count == 0 && !pool->shutdown) {
            pthread_cond_wait(&(pool->notify), &(pool->lock));
        }

        /* 收到关闭信号且无任务，退出 */
        if (pool->shutdown && pool->task_count == 0) {
            pthread_mutex_unlock(&(pool->lock));
            pthread_exit(NULL);
        }

        /* 取出任务 */
        task = pool->head;
        if (task != NULL) {
            pool->head = task->next;
            if (pool->head == NULL) {
                pool->tail = NULL;
            }
            pool->task_count--;
        }

        pthread_mutex_unlock(&(pool->lock));

        /* 执行任务 */
        if (task != NULL) {
            (*(task->function))(task->arg);
            free(task);
        }
    }
    return NULL;
}

thread_pool_t *thread_pool_create(int thread_count) {
    thread_pool_t *pool;
    int i;

    if (thread_count <= 0 || thread_count > 256) {
        fprintf(stderr, "thread_pool: invalid thread count %d\n", thread_count);
        return NULL;
    }

    /* 分配线程池结构体内存 */
    pool = (thread_pool_t *)malloc(sizeof(thread_pool_t));
    if (pool == NULL) {
        perror("thread_pool: malloc pool");
        return NULL;
    }

    pool->thread_count = 0;
    pool->task_count   = 0;
    pool->shutdown     = 0;
    pool->started      = 0;
    pool->head         = NULL;
    pool->tail         = NULL;

    /* 初始化互斥锁和条件变量 */
    if (pthread_mutex_init(&(pool->lock), NULL) != 0) {
        perror("thread_pool: mutex_init");
        free(pool);
        return NULL;
    }
    if (pthread_cond_init(&(pool->notify), NULL) != 0) {
        perror("thread_pool: cond_init");
        pthread_mutex_destroy(&(pool->lock));
        free(pool);
        return NULL;
    }

    /* 分配线程数组 */
    pool->threads = (pthread_t *)malloc(sizeof(pthread_t) * thread_count);
    if (pool->threads == NULL) {
        perror("thread_pool: malloc threads");
        pthread_cond_destroy(&(pool->notify));
        pthread_mutex_destroy(&(pool->lock));
        free(pool);
        return NULL;
    }

    /* 创建工作线程 */
    for (i = 0; i < thread_count; i++) {
        if (pthread_create(&(pool->threads[i]), NULL,
                          thread_pool_worker, (void *)pool) != 0) {
            perror("thread_pool: pthread_create");
            /* 关闭已创建的线程 */
            thread_pool_destroy(pool);
            return NULL;
        }
        pool->thread_count++;
        pool->started++;
    }

    return pool;
}

int thread_pool_add_task(thread_pool_t *pool,
                         void (*function)(void *), void *arg) {
    task_t *task;

    if (pool == NULL || function == NULL) {
        return -1;
    }

    /* 分配任务节点 */
    task = (task_t *)malloc(sizeof(task_t));
    if (task == NULL) {
        perror("thread_pool: malloc task");
        return -1;
    }
    task->function = function;
    task->arg      = arg;
    task->next     = NULL;

    pthread_mutex_lock(&(pool->lock));

    /* 添加到任务队列尾部 */
    if (pool->head == NULL) {
        pool->head = task;
        pool->tail = task;
    } else {
        pool->tail->next = task;
        pool->tail = task;
    }
    pool->task_count++;

    /* 通知一个等待的工作线程 */
    pthread_cond_signal(&(pool->notify));
    pthread_mutex_unlock(&(pool->lock));

    return 0;
}

int thread_pool_destroy(thread_pool_t *pool) {
    int i;
    task_t *curr, *next;

    if (pool == NULL) {
        return -1;
    }

    pthread_mutex_lock(&(pool->lock));

    /* 设置关闭标志并广播唤醒所有线程 */
    pool->shutdown = 1;
    pthread_cond_broadcast(&(pool->notify));
    pthread_mutex_unlock(&(pool->lock));

    /* 等待所有线程结束 */
    for (i = 0; i < pool->thread_count; i++) {
        pthread_join(pool->threads[i], NULL);
    }

    /* 释放剩余任务 */
    curr = pool->head;
    while (curr != NULL) {
        next = curr->next;
        free(curr);
        curr = next;
    }

    /* 清理资源 */
    free(pool->threads);
    pthread_mutex_destroy(&(pool->lock));
    pthread_cond_destroy(&(pool->notify));
    free(pool);

    return 0;
}

int thread_pool_task_count(thread_pool_t *pool) {
    int count;
    if (pool == NULL) return -1;
    pthread_mutex_lock(&(pool->lock));
    count = pool->task_count;
    pthread_mutex_unlock(&(pool->lock));
    return count;
}
