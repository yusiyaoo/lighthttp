#ifndef HTTP_H
#define HTTP_H

#include <sys/socket.h>

/* HTTP方法 */
typedef enum {
    HTTP_GET     = 0,
    HTTP_POST    = 1,
    HTTP_HEAD    = 2,
    HTTP_UNKNOWN = 99
} http_method_t;

/* HTTP请求结构体 */
typedef struct {
    http_method_t   method;          /* 请求方法 */
    char            path[1024];      /* 请求路径 */
    char            query_string[2048]; /* 查询字符串 */
    char            version[16];     /* HTTP版本 */
    char            host[256];       /* Host头 */
    char            content_type[128]; /* Content-Type */
    char            user_agent[256]; /* User-Agent */
    int             content_length;  /* Content-Length */
    int             keep_alive;      /* 是否Keep-Alive */
    char           *body;            /* 请求体(GET为NULL) */
    int             body_size;       /* 请求体大小 */
} http_request_t;

/* HTTP响应结构体 */
typedef struct {
    int             status_code;     /* 状态码 */
    char            status_msg[64];  /* 状态描述 */
    char            content_type[128]; /* Content-Type */
    int             content_length;  /* Content-Length */
    char           *body;            /* 响应体 */
    int             keep_alive;      /* 是否保持连接 */
    /* 额外的响应头 */
    char            extra_headers[1024];
} http_response_t;

/* MIME类型映射 */
typedef struct {
    char *ext;
    char *mime_type;
} mime_map_t;

/**
 * 初始化HTTP请求结构体
 */
void http_request_init(http_request_t *req);

/**
 * 解析HTTP请求
 * @param req       请求结构体指针
 * @param raw_data  原始请求数据
 * @param data_len  数据长度
 * @return 成功返回0，失败返回-1
 */
int http_parse_request(http_request_t *req, const char *raw_data, int data_len);

/**
 * 初始化HTTP响应结构体
 */
void http_response_init(http_response_t *resp);

/**
 * 构建HTTP响应字符串
 * @param resp       响应结构体指针
 * @param buf        输出缓冲区
 * @param buf_size   缓冲区大小
 * @return 实际写入的字节数
 */
int http_build_response(const http_response_t *resp, char *buf, int buf_size);

/**
 * 根据文件扩展名获取MIME类型
 * @param filepath  文件路径
 * @return MIME类型字符串
 */
const char *http_get_mime_type(const char *filepath);

/**
 * 获取HTTP状态码对应的描述信息
 * @param code  状态码
 * @return 描述字符串
 */
const char *http_get_status_msg(int code);

/**
 * 释放HTTP请求中的动态分配内存
 */
void http_request_free(http_request_t *req);

/**
 * 释放HTTP响应中的动态分配内存
 */
void http_response_free(http_response_t *resp);

#endif /* HTTP_H */
