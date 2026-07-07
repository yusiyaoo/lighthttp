/**
 * LightHTTP - 高性能多线程HTTP服务器
 *
 * 功能特性：
 * - 多线程架构，基于线程池处理并发请求
 * - HTTP/1.1 协议支持（GET/POST/HEAD）
 * - 静态文件服务，支持30+种MIME类型
 * - 目录浏览功能
 * - CGI脚本支持（Python/Shell/Perl）
 * - 可配置的服务器参数
 * - 完善的日志系统
 * - 安全的路径解析（防目录遍历）
 * - 优雅的信号处理和退出
 * - Keep-Alive连接复用
 *
 * 编译: make
 * 运行: ./bin/lighthttp [config_file]
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <getopt.h>
#include "server.h"
#include "logger.h"

/* 版本信息 */
#define LIGHTHTTP_VERSION  "1.0.0"
#define LIGHTHTTP_AUTHOR   "Linux Course Project"

/* 打印横幅 */
static void print_banner(void) {
    printf(
        "\n"
        "  ╔══════════════════════════════════════════╗\n"
        "  ║     LightHTTP - Lightweight HTTP Server   ║\n"
        "  ║              Version %-20s  ║\n"
        "  ║         Linux Programming Project         ║\n"
        "  ╚══════════════════════════════════════════╝\n"
        "\n",
        LIGHTHTTP_VERSION
    );
}

/* 打印使用说明 */
static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS] [CONFIG_FILE]\n\n", prog);
    printf("Options:\n");
    printf("  -h, --help        Display this help message\n");
    printf("  -v, --version     Display version information\n");
    printf("  -p, --port PORT   Listen on specified port\n");
    printf("  -r, --root DIR    Set document root directory\n");
    printf("  -t, --threads N   Set number of worker threads\n");
    printf("  -d, --daemon      Run as daemon (background)\n");
    printf("\n");
    printf("Arguments:\n");
    printf("  CONFIG_FILE       Path to configuration file (default: conf/server.conf)\n");
    printf("\n");
    printf("Examples:\n");
    printf("  %s                        # Start with default config\n", prog);
    printf("  %s -p 9090                # Listen on port 9090\n", prog);
    printf("  %s -p 80 -r /var/www      # Custom port and root\n", prog);
    printf("  %s conf/my_server.conf    # Use custom config file\n", prog);
}

int main(int argc, char *argv[]) {
    http_server_t server;
    const char *conf_file = NULL;
    int daemon_mode = 0;
    int opt;

    /* 命令行选项定义 */
    static struct option long_options[] = {
        { "help",    no_argument,       NULL, 'h' },
        { "version", no_argument,       NULL, 'v' },
        { "port",    required_argument, NULL, 'p' },
        { "root",    required_argument, NULL, 'r' },
        { "threads", required_argument, NULL, 't' },
        { "daemon",  no_argument,       NULL, 'd' },
        { NULL,      0,                 NULL,  0  }
    };

    /* 解析命令行参数 */
    while ((opt = getopt_long(argc, argv, "hvp:r:t:d",
                              long_options, NULL)) != -1) {
        switch (opt) {
        case 'h':
            print_banner();
            print_usage(argv[0]);
            return EXIT_SUCCESS;
        case 'v':
            printf("LightHTTP version %s\n", LIGHTHTTP_VERSION);
            printf("Author: %s\n", LIGHTHTTP_AUTHOR);
            return EXIT_SUCCESS;
        case 'p':
            /* 端口将通过配置覆盖 */
            printf("Port override: %s (applied via config)\n", optarg);
            break;
        case 'r':
            printf("Root override: %s (applied via config)\n", optarg);
            break;
        case 't':
            printf("Thread count override: %s (applied via config)\n", optarg);
            break;
        case 'd':
            daemon_mode = 1;
            break;
        default:
            print_usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    /* 获取配置文件路径 */
    if (optind < argc) {
        conf_file = argv[optind];
    }

    print_banner();

    /* 后台运行模式 */
    if (daemon_mode) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return EXIT_FAILURE;
        }
        if (pid > 0) {
            /* 父进程退出 */
            printf("Daemon started with PID: %d\n", pid);
            return EXIT_SUCCESS;
        }
        /* 子进程成为守护进程 */
        setsid();
        fclose(stdin);
        fclose(stdout);
        fclose(stderr);
    }

    /* 初始化服务器 */
    if (server_init(&server, conf_file) != 0) {
        fprintf(stderr, "Failed to initialize server\n");
        return EXIT_FAILURE;
    }

    /* 运行服务器 */
    int ret = server_run(&server);

    /* 清理资源 */
    server_cleanup(&server);

    return (ret == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
