#ifndef SERVER_H
#define SERVER_H

#include <netinet/in.h>
#include "config.h"
#include "thread_pool.h"
#include "http.h"

/* 连接上下文结构体 */
typedef struct {
    int                 client_fd;      /* 客户端socket */
    struct sockaddr_in  client_addr;    /* 客户端地址 */
    server_config_t    *config;         /* 服务器配置 */
    int                 keep_alive;     /* 是否保持连接 */
} conn_ctx_t;

/* 服务器结构体 */
typedef struct {
    int                 listen_fd;      /* 监听socket */
    server_config_t     config;         /* 服务器配置 */
    thread_pool_t      *pool;           /* 线程池 */
    volatile int        running;        /* 运行标志 */
    int                 conn_count;     /* 当前连接数 */
    pthread_mutex_t     conn_mutex;     /* 连接计数锁 */
} http_server_t;

/**
 * 初始化服务器
 * @param server     服务器结构体指针
 * @param conf_file  配置文件路径 (NULL使用默认配置)
 * @return 成功返回0，失败返回-1
 */
int server_init(http_server_t *server, const char *conf_file);

/**
 * 启动服务器主循环
 * @param server  服务器结构体指针
 * @return 成功返回0，失败返回-1
 */
int server_run(http_server_t *server);

/**
 * 停止服务器
 * @param server  服务器结构体指针
 */
void server_stop(http_server_t *server);

/**
 * 清理服务器资源
 * @param server  服务器结构体指针
 */
void server_cleanup(http_server_t *server);

/**
 * 设置信号处理函数
 */
void server_setup_signals(void);

#endif /* SERVER_H */
