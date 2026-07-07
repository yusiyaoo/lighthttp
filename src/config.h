#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

/* 服务器配置结构体 */
typedef struct {
    /* 网络配置 */
    char    host[64];           /* 绑定地址 */
    int     port;               /* 监听端口 */
    int     backlog;            /* 最大等待连接数 */

    /* 线程池配置 */
    int     thread_count;       /* 工作线程数 */
    int     max_connections;    /* 最大并发连接数 */

    /* 文件服务配置 */
    char    root_dir[512];      /* Web根目录 */
    char    index_file[64];     /* 默认索引文件 */

    /* 超时配置 */
    int     keep_alive_timeout; /* Keep-Alive超时(秒) */
    int     request_timeout;    /* 请求超时(秒) */

    /* 日志配置 */
    char    log_file[256];      /* 日志文件路径 */
    int     log_level;          /* 日志级别 (0-4) */

    /* 功能开关 */
    int     enable_dir_listing; /* 是否启用目录列表 */
    int     enable_cgi;         /* 是否启用CGI */
    int     enable_keep_alive;  /* 是否启用Keep-Alive */

    /* 访问控制 */
    int     max_request_size;   /* 最大请求体大小(字节) */
} server_config_t;

/**
 * 初始化默认配置
 * @param config  配置结构体指针
 */
void config_init_default(server_config_t *config);

/**
 * 从文件加载配置
 * @param config     配置结构体指针
 * @param filepath   配置文件路径
 * @return 成功返回0，失败返回-1
 */
int config_load(server_config_t *config, const char *filepath);

/**
 * 打印当前配置（调试用）
 * @param config  配置结构体指针
 */
void config_print(const server_config_t *config);

#endif /* CONFIG_H */
