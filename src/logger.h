#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>

/* 日志级别 */
typedef enum {
    LOG_DEBUG = 0,
    LOG_INFO  = 1,
    LOG_WARN  = 2,
    LOG_ERROR = 3,
    LOG_FATAL = 4
} log_level_t;

/**
 * 初始化日志系统
 * @param filepath  日志文件路径（NULL则输出到stdout）
 * @param level     最低日志级别
 * @return 成功返回0，失败返回-1
 */
int logger_init(const char *filepath, log_level_t level);

/**
 * 写入日志
 * @param level  日志级别
 * @param file   源文件名 (__FILE__)
 * @param line   行号 (__LINE__)
 * @param fmt    格式化字符串
 * @param ...    可变参数
 */
void logger_write(log_level_t level, const char *file, int line,
                  const char *fmt, ...);

/**
 * 关闭日志系统
 */
void logger_close(void);

/* 便捷日志宏 */
#define LOG_DEBUG(fmt, ...) \
    logger_write(LOG_DEBUG, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#define LOG_INFO(fmt, ...) \
    logger_write(LOG_INFO,  __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) \
    logger_write(LOG_WARN,  __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) \
    logger_write(LOG_ERROR, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#define LOG_FATAL(fmt, ...) \
    logger_write(LOG_FATAL, __FILE__, __LINE__, fmt, ##__VA_ARGS__)

#endif /* LOGGER_H */
