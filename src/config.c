#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "config.h"

/* 去除字符串首尾空白字符 */
static char *trim(char *str) {
    char *end;

    /* 去除前导空白 */
    while (isspace((unsigned char)*str)) str++;

    if (*str == '\0') return str;

    /* 去除尾部空白 */
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    *(end + 1) = '\0';

    return str;
}

void config_init_default(server_config_t *config) {
    strcpy(config->host, "0.0.0.0");
    config->port = 8080;
    config->backlog = 128;
    config->thread_count = 8;
    config->max_connections = 1024;
    strcpy(config->root_dir, "./www");
    strcpy(config->index_file, "index.html");
    config->keep_alive_timeout = 5;
    config->request_timeout = 30;
    strcpy(config->log_file, "./logs/server.log");
    config->log_level = 1;  /* INFO */
    config->enable_dir_listing = 1;
    config->enable_cgi = 1;
    config->enable_keep_alive = 1;
    config->max_request_size = 8388608;  /* 8MB */
}

int config_load(server_config_t *config, const char *filepath) {
    FILE *fp;
    char line[512];
    char key[128], value[384];
    int line_num = 0;

    fp = fopen(filepath, "r");
    if (fp == NULL) {
        perror("config: fopen");
        return -1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        line_num++;

        char *trimmed = trim(line);

        /* 跳过空行和注释行 */
        if (trimmed[0] == '\0' || trimmed[0] == '#') {
            continue;
        }

        /* 解析 key = value */
        char *eq = strchr(trimmed, '=');
        if (eq == NULL) {
            fprintf(stderr, "config: syntax error at line %d\n", line_num);
            continue;
        }

        /* 分离key */
        size_t key_len = (size_t)(eq - trimmed);
        if (key_len >= sizeof(key)) key_len = sizeof(key) - 1;
        strncpy(key, trimmed, key_len);
        key[key_len] = '\0';
        char *key_trimmed = trim(key);

        /* 分离value */
        strncpy(value, eq + 1, sizeof(value) - 1);
        value[sizeof(value) - 1] = '\0';
        char *val_trimmed = trim(value);

        /* 根据key设置配置项 */
        if (strcmp(key_trimmed, "host") == 0) {
            strncpy(config->host, val_trimmed, sizeof(config->host) - 1);
        } else if (strcmp(key_trimmed, "port") == 0) {
            config->port = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "backlog") == 0) {
            config->backlog = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "thread_count") == 0) {
            config->thread_count = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "max_connections") == 0) {
            config->max_connections = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "root_dir") == 0) {
            strncpy(config->root_dir, val_trimmed, sizeof(config->root_dir) - 1);
        } else if (strcmp(key_trimmed, "index_file") == 0) {
            strncpy(config->index_file, val_trimmed, sizeof(config->index_file) - 1);
        } else if (strcmp(key_trimmed, "keep_alive_timeout") == 0) {
            config->keep_alive_timeout = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "request_timeout") == 0) {
            config->request_timeout = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "log_file") == 0) {
            strncpy(config->log_file, val_trimmed, sizeof(config->log_file) - 1);
        } else if (strcmp(key_trimmed, "log_level") == 0) {
            config->log_level = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "enable_dir_listing") == 0) {
            config->enable_dir_listing = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "enable_cgi") == 0) {
            config->enable_cgi = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "enable_keep_alive") == 0) {
            config->enable_keep_alive = atoi(val_trimmed);
        } else if (strcmp(key_trimmed, "max_request_size") == 0) {
            config->max_request_size = atoi(val_trimmed);
        } else {
            fprintf(stderr, "config: unknown key '%s' at line %d\n",
                   key_trimmed, line_num);
        }
    }

    fclose(fp);
    return 0;
}

void config_print(const server_config_t *config) {
    printf("===== Server Configuration =====\n");
    printf("  host:               %s\n", config->host);
    printf("  port:               %d\n", config->port);
    printf("  backlog:            %d\n", config->backlog);
    printf("  thread_count:       %d\n", config->thread_count);
    printf("  max_connections:    %d\n", config->max_connections);
    printf("  root_dir:           %s\n", config->root_dir);
    printf("  index_file:         %s\n", config->index_file);
    printf("  keep_alive_timeout: %d\n", config->keep_alive_timeout);
    printf("  request_timeout:    %d\n", config->request_timeout);
    printf("  log_file:           %s\n", config->log_file);
    printf("  log_level:          %d\n", config->log_level);
    printf("  enable_dir_listing: %d\n", config->enable_dir_listing);
    printf("  enable_cgi:         %d\n", config->enable_cgi);
    printf("  enable_keep_alive:  %d\n", config->enable_keep_alive);
    printf("  max_request_size:   %d\n", config->max_request_size);
    printf("================================\n");
}
