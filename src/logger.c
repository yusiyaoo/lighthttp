#include <stdlib.h>
#include <stdarg.h>
#include <time.h>
#include <string.h>
#include <pthread.h>
#include "logger.h"

static FILE *log_file = NULL;
static log_level_t min_level = LOG_INFO;
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* 日志级别对应的字符串 */
static const char *level_strings[] = {
    "DEBUG",
    "INFO",
    "WARN",
    "ERROR",
    "FATAL"
};

int logger_init(const char *filepath, log_level_t level) {
    min_level = level;

    if (filepath == NULL || strcmp(filepath, "stdout") == 0) {
        log_file = stdout;
        return 0;
    }

    log_file = fopen(filepath, "a");
    if (log_file == NULL) {
        perror("logger: fopen");
        log_file = stdout;
        return -1;
    }

    /* 设置为行缓冲模式 */
    setvbuf(log_file, NULL, _IOLBF, 1024);
    return 0;
}

void logger_write(log_level_t level, const char *file, int line,
                  const char *fmt, ...) {
    va_list args;
    time_t now;
    struct tm *tm_info;
    char time_buf[32];

    if (level < min_level || log_file == NULL) {
        return;
    }

    /* 获取当前时间 */
    now = time(NULL);
    tm_info = localtime(&now);
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);

    pthread_mutex_lock(&log_mutex);

    /* 输出: [时间] [级别] (文件:行号) 消息 */
    fprintf(log_file, "[%s] [%-5s] (%s:%d) ",
            time_buf, level_strings[level], file, line);

    va_start(args, fmt);
    vfprintf(log_file, fmt, args);
    va_end(args);

    fprintf(log_file, "\n");
    fflush(log_file);

    pthread_mutex_unlock(&log_mutex);

    /* FATAL级别日志输出后终止程序 */
    if (level == LOG_FATAL) {
        fprintf(stderr, "FATAL: ");
        va_start(args, fmt);
        vfprintf(stderr, fmt, args);
        va_end(args);
        fprintf(stderr, "\n");
        exit(EXIT_FAILURE);
    }
}

void logger_close(void) {
    pthread_mutex_lock(&log_mutex);
    if (log_file != NULL && log_file != stdout) {
        fclose(log_file);
        log_file = NULL;
    }
    pthread_mutex_unlock(&log_mutex);
}
