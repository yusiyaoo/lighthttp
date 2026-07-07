#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <dirent.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include "server.h"
#include "logger.h"

/* 全局服务器指针（用于信号处理） */
static http_server_t *g_server = NULL;

/* 信号处理函数 */
static void signal_handler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        LOG_INFO("Received signal %d, shutting down...", sig);
        if (g_server != NULL) {
            server_stop(g_server);
        }
    } else if (sig == SIGPIPE) {
        /* 忽略SIGPIPE（客户端断开连接时写入会触发） */
        LOG_DEBUG("SIGPIPE received (client disconnected)");
    } else if (sig == SIGCHLD) {
        /* 回收CGI子进程 */
        while (waitpid(-1, NULL, WNOHANG) > 0);
    }
}

void server_setup_signals(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGCHLD, &sa, NULL);

    /* 忽略SIGPIPE */
    sa.sa_handler = SIG_IGN;
    sigaction(SIGPIPE, &sa, NULL);
}

/* 设置socket选项 */
static int set_socket_options(int fd) {
    int opt = 1;

    /* SO_REUSEADDR: 允许重用本地地址 */
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        LOG_ERROR("setsockopt SO_REUSEADDR failed: %s", strerror(errno));
        return -1;
    }

    /* TCP_NODELAY: 禁用Nagle算法，减少延迟 */
    if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt)) < 0) {
        LOG_ERROR("setsockopt TCP_NODELAY failed: %s", strerror(errno));
        return -1;
    }

    return 0;
}

int server_init(http_server_t *server, const char *conf_file) {
    struct sockaddr_in addr;

    memset(server, 0, sizeof(http_server_t));

    /* 加载配置 */
    config_init_default(&server->config);
    if (conf_file != NULL) {
        if (config_load(&server->config, conf_file) != 0) {
            LOG_WARN("Failed to load config file '%s', using defaults", conf_file);
        }
    }

    /* 初始化日志 */
    logger_init(server->config.log_file,
                (log_level_t)server->config.log_level);
    LOG_INFO("LightHTTP Server starting...");

    /* 打印配置 */
    LOG_INFO("Configuration loaded:");
    LOG_INFO("  Listen: %s:%d", server->config.host, server->config.port);
    LOG_INFO("  Root: %s", server->config.root_dir);
    LOG_INFO("  Threads: %d", server->config.thread_count);

    /* 创建socket */
    server->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server->listen_fd < 0) {
        LOG_FATAL("Failed to create socket: %s", strerror(errno));
        return -1;
    }

    /* 设置socket选项 */
    if (set_socket_options(server->listen_fd) != 0) {
        close(server->listen_fd);
        return -1;
    }

    /* 绑定地址 */
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(server->config.port);

    if (strcmp(server->config.host, "0.0.0.0") == 0) {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        if (inet_pton(AF_INET, server->config.host, &addr.sin_addr) <= 0) {
            LOG_FATAL("Invalid host address: %s", server->config.host);
            close(server->listen_fd);
            return -1;
        }
    }

    if (bind(server->listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        LOG_FATAL("Failed to bind to %s:%d: %s",
                  server->config.host, server->config.port, strerror(errno));
        close(server->listen_fd);
        return -1;
    }

    /* 开始监听 */
    if (listen(server->listen_fd, server->config.backlog) < 0) {
        LOG_FATAL("Failed to listen: %s", strerror(errno));
        close(server->listen_fd);
        return -1;
    }

    /* 创建线程池 */
    server->pool = thread_pool_create(server->config.thread_count);
    if (server->pool == NULL) {
        LOG_FATAL("Failed to create thread pool");
        close(server->listen_fd);
        return -1;
    }

    /* 初始化连接计数器 */
    pthread_mutex_init(&server->conn_mutex, NULL);
    server->conn_count = 0;
    server->running = 1;

    /* 设置信号处理 */
    server_setup_signals();
    g_server = server;

    LOG_INFO("Server initialized successfully on %s:%d",
             server->config.host, server->config.port);
    return 0;
}

/* ============ 文件服务相关函数 ============ */

/**
 * 安全地构建文件路径，防止目录遍历
 */
static int build_safe_path(const char *root_dir, const char *uri_path,
                           char *out_path, size_t out_size) {
    /* 规范化路径 */
    if (snprintf(out_path, out_size, "%s%s", root_dir, uri_path) >= (int)out_size) {
        return -1;
    }

    /* 解析符号链接和.. */
    char resolved[1024];
    if (realpath(out_path, resolved) == NULL) {
        return -1;
    }

    char root_real[1024];
    if (realpath(root_dir, root_real) == NULL) {
        return -1;
    }

    /* 确保解析后的路径在root_dir范围内 */
    size_t root_len = strlen(root_real);
    if (strncmp(resolved, root_real, root_len) != 0 ||
        (resolved[root_len] != '\0' && resolved[root_len] != '/')) {
        return -1;
    }

    strncpy(out_path, resolved, out_size - 1);
    out_path[out_size - 1] = '\0';
    return 0;
}

/**
 * 生成目录列表HTML
 */
static char *generate_dir_listing(const char *dir_path, const char *uri_path) {
    DIR *dir;
    struct dirent *entry;
    struct stat st;
    char filepath[1024];
    char time_buf[64];
    char *html;
    size_t html_size = 65536;  /* 预分配64KB */
    size_t offset = 0;

    dir = opendir(dir_path);
    if (dir == NULL) {
        return NULL;
    }

    html = (char *)malloc(html_size);
    if (html == NULL) {
        closedir(dir);
        return NULL;
    }

    /* HTML头部 */
    offset += snprintf(html + offset, html_size - offset,
        "<!DOCTYPE html>\n"
        "<html lang=\"zh-CN\">\n"
        "<head>\n"
        "<meta charset=\"UTF-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
        "<title>Directory listing for %s</title>\n"
        "<style>\n"
        "  body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; "
        "max-width: 900px; margin: 40px auto; padding: 0 20px; "
        "background: #f5f5f5; color: #333; }\n"
        "  h1 { color: #2c3e50; border-bottom: 2px solid #3498db; "
        "padding-bottom: 10px; }\n"
        "  table { width: 100%%; border-collapse: collapse; "
        "background: white; box-shadow: 0 2px 4px rgba(0,0,0,0.1); "
        "border-radius: 4px; overflow: hidden; }\n"
        "  th { background: #3498db; color: white; padding: 12px; text-align: left; }\n"
        "  td { padding: 10px 12px; border-bottom: 1px solid #eee; }\n"
        "  tr:hover { background: #f8f9fa; }\n"
        "  a { color: #2980b9; text-decoration: none; }\n"
        "  a:hover { text-decoration: underline; }\n"
        "  .dir::before { content: '📁 '; }\n"
        "  .file::before { content: '📄 '; }\n"
        "  .size { text-align: right; }\n"
        "  .footer { margin-top: 20px; font-size: 0.85em; color: #888; }\n"
        "</style>\n"
        "</head>\n"
        "<body>\n"
        "<h1>📂 Directory listing for %s</h1>\n"
        "<table>\n"
        "<tr><th>Name</th><th>Size</th><th>Modified</th></tr>\n"
        "<tr><td class=\"dir\"><a href=\"..\">..</a></td><td></td><td></td></tr>\n",
        uri_path, uri_path);

    /* 遍历目录 */
    while ((entry = readdir(dir)) != NULL && offset < html_size - 256) {
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        snprintf(filepath, sizeof(filepath), "%s/%s", dir_path, entry->d_name);
        if (stat(filepath, &st) != 0) continue;

        strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M",
                 localtime(&st.st_mtime));

        int is_dir = S_ISDIR(st.st_mode);
        const char *css_class = is_dir ? "dir" : "file";
        const char *trailing_slash = is_dir ? "/" : "";

        /* 格式化文件大小 */
        char size_str[32];
        if (is_dir) {
            size_str[0] = '-';
            size_str[1] = '\0';
        } else if (st.st_size < 1024) {
            snprintf(size_str, sizeof(size_str), "%ld B", (long)st.st_size);
        } else if (st.st_size < 1048576) {
            snprintf(size_str, sizeof(size_str), "%.1f KB", st.st_size / 1024.0);
        } else {
            snprintf(size_str, sizeof(size_str), "%.1f MB", st.st_size / 1048576.0);
        }

        /* URL编码特殊字符 */
        char encoded_name[512];
        char *ep = encoded_name;
        for (char *p = entry->d_name; *p && ep - encoded_name < 500; p++) {
            if (*p == ' ' || *p == '&' || *p == '?' || *p == '#' || *p == '%') {
                ep += snprintf(ep, 4, "%%%02X", (unsigned char)*p);
            } else {
                *ep++ = *p;
            }
        }
        *ep = '\0';

        offset += snprintf(html + offset, html_size - offset,
            "<tr><td class=\"%s\"><a href=\"%s%s\">%s</a></td>"
            "<td class=\"size\">%s</td><td>%s</td></tr>\n",
            css_class, encoded_name, trailing_slash, entry->d_name,
            size_str, time_buf);
    }

    closedir(dir);

    /* HTML尾部 */
    offset += snprintf(html + offset, html_size - offset,
        "</table>\n"
        "<div class=\"footer\">LightHTTP Server - Directory Listing</div>\n"
        "</body>\n</html>\n");

    return html;
}

/**
 * 执行CGI脚本
 */
static int execute_cgi(const char *script_path, http_request_t *req,
                       http_response_t *resp) {
    int pipe_stdin[2], pipe_stdout[2];
    pid_t pid;
    char cgi_path[1024];
    char script_dir[512];

    if (pipe(pipe_stdin) < 0 || pipe(pipe_stdout) < 0) {
        LOG_ERROR("CGI pipe failed: %s", strerror(errno));
        return -1;
    }

    pid = fork();
    if (pid < 0) {
        LOG_ERROR("CGI fork failed: %s", strerror(errno));
        close(pipe_stdin[0]); close(pipe_stdin[1]);
        close(pipe_stdout[0]); close(pipe_stdout[1]);
        return -1;
    }

    if (pid == 0) {
        /* 子进程：执行CGI脚本 */
        close(pipe_stdin[1]);
        close(pipe_stdout[0]);

        /* 重定向stdin/stdout */
        dup2(pipe_stdin[0], STDIN_FILENO);
        dup2(pipe_stdout[1], STDOUT_FILENO);
        close(pipe_stdin[0]);
        close(pipe_stdout[1]);

        /* 设置环境变量 */
        char port_str[16];
        char content_len_str[32];
        snprintf(port_str, sizeof(port_str), "%d", 8080);
        snprintf(content_len_str, sizeof(content_len_str), "%d",
                 req->content_length);

        setenv("GATEWAY_INTERFACE", "CGI/1.1", 1);
        setenv("SERVER_PROTOCOL", "HTTP/1.1", 1);
        setenv("REQUEST_METHOD",
               req->method == HTTP_GET ? "GET" :
               req->method == HTTP_POST ? "POST" : "HEAD", 1);
        setenv("SCRIPT_NAME", req->path, 1);
        setenv("QUERY_STRING", req->query_string, 1);
        setenv("CONTENT_TYPE", req->content_type, 1);
        setenv("CONTENT_LENGTH", content_len_str, 1);
        setenv("SERVER_PORT", port_str, 1);
        setenv("REMOTE_ADDR", "127.0.0.1", 1);

        /* 提取脚本目录 */
        strncpy(script_dir, script_path, sizeof(script_dir) - 1);
        char *last_slash = strrchr(script_dir, '/');
        if (last_slash != NULL) {
            *last_slash = '\0';
            setenv("SCRIPT_FILENAME", script_path, 1);
            if (chdir(script_dir) == -1) {
                /* directory change failed, continue anyway */
            }
        }

        /* 构建CGI可执行路径并直接执行编译好的二进制程序 */
        snprintf(cgi_path, sizeof(cgi_path), "%s", script_path);

        /* 直接执行编译后的CGI二进制程序（C语言编译生成） */
        execl(cgi_path, cgi_path, (char *)NULL);

        /* 执行失败 */
        printf("Content-Type: text/html\r\n\r\n");
        printf("<h1>500 CGI Execution Failed</h1>");
        exit(EXIT_FAILURE);
    }

    /* 父进程 */
    close(pipe_stdin[0]);
    close(pipe_stdout[1]);

    /* 写入POST数据到CGI stdin */
    if (req->body != NULL && req->body_size > 0) {
        ssize_t written = write(pipe_stdin[1], req->body, req->body_size);
        (void)written;
    }
    close(pipe_stdin[1]);

    /* 读取CGI输出 */
    char cgi_output[65536];
    ssize_t total_read = 0;
    ssize_t n;
    while (total_read < (ssize_t)sizeof(cgi_output) - 1) {
        n = read(pipe_stdout[0], cgi_output + total_read,
                 sizeof(cgi_output) - 1 - total_read);
        if (n <= 0) break;
        total_read += n;
    }
    cgi_output[total_read] = '\0';
    close(pipe_stdout[0]);

    /* 等待CGI进程结束 */
    int status;
    waitpid(pid, &status, 0);

    /* 解析CGI输出 */
    char *header_end = strstr(cgi_output, "\r\n\r\n");
    if (header_end == NULL) {
        header_end = strstr(cgi_output, "\n\n");
    }

    if (header_end != NULL) {
        /* 有CGI头部 */
        char *body_start = header_end;
        if (*body_start == '\r') body_start += 2;
        if (*body_start == '\n') body_start += 2;

        /* 解析Content-Type */
        char *ct = strstr(cgi_output, "Content-Type:");
        if (ct == NULL) ct = strstr(cgi_output, "Content-type:");
        if (ct != NULL && ct < header_end) {
            ct += 13;
            while (*ct == ' ') ct++;
            char *eol = strpbrk(ct, "\r\n");
            if (eol != NULL) {
                size_t len = (size_t)(eol - ct);
                if (len < sizeof(resp->content_type)) {
                    strncpy(resp->content_type, ct, len);
                    resp->content_type[len] = '\0';
                }
            }
        }

        resp->body = strdup(body_start);
    } else {
        /* 无CGI头部，整个输出作为响应体 */
        resp->body = strdup(cgi_output);
    }

    resp->status_code = 200;
    strcpy(resp->status_msg, "OK");
    return 0;
}

/**
 * 处理HTTP请求
 */
static void handle_http_request(http_request_t *req, http_response_t *resp,
                                server_config_t *config) {
    char filepath[1024];
    struct stat st;

    /* 检查请求方法 */
    if (req->method != HTTP_GET && req->method != HTTP_POST &&
        req->method != HTTP_HEAD) {
        resp->status_code = 501;
        strcpy(resp->status_msg, "Not Implemented");
        resp->body = strdup(
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>501 Not Implemented</title></head>"
            "<body><h1>501 Not Implemented</h1>"
            "<p>The request method is not supported by this server.</p>"
            "</body></html>");
        strcpy(resp->content_type, "text/html; charset=utf-8");
        return;
    }

    /* 检查路径长度 */
    if (strlen(req->path) >= 1023) {
        resp->status_code = 414;
        strcpy(resp->status_msg, "URI Too Long");
        resp->body = strdup(
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>414 URI Too Long</title></head>"
            "<body><h1>414 URI Too Long</h1></body></html>");
        return;
    }

    /* 安全构建文件路径 */
    if (build_safe_path(config->root_dir, req->path,
                        filepath, sizeof(filepath)) != 0) {
        /* 检查朴素路径是否存在（区分403和404） */
        char naive_path[1024];
        snprintf(naive_path, sizeof(naive_path), "%s%s",
                config->root_dir, req->path);
        if (access(naive_path, F_OK) != 0) {
            /* 文件本身就不存在 → 404 */
            resp->status_code = 404;
            strcpy(resp->status_msg, "Not Found");
        } else {
            /* 文件存在但路径不安全 → 403 */
            resp->status_code = 403;
            strcpy(resp->status_msg, "Forbidden");
        }
        resp->body = strdup(resp->status_code == 404 ?
            "<!DOCTYPE html><html lang=\"zh-CN\">"
            "<head><meta charset=\"UTF-8\">"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">"
            "<title>404 Not Found</title>"
            "<style>body{font-family:Arial,sans-serif;text-align:center;padding:80px 20px;"
            "background:#f8f9fa;}"
            "h1{font-size:72px;color:#e74c3c;margin:0}"
            "p{font-size:18px;color:#666}"
            "a{color:#3498db}"
            "</style></head>"
            "<body><h1>404</h1>"
            "<p>The requested URL was not found on this server.</p>"
            "<p><a href=\"/\">Return to Home</a></p>"
            "</body></html>" :
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>403 Forbidden</title></head>"
            "<body><h1>403 Forbidden</h1>"
            "<p>Access to this resource is denied.</p>"
            "</body></html>");
        return;
    }

    /* 获取文件信息 */
    if (stat(filepath, &st) != 0) {
        /* 文件不存在 */
        resp->status_code = 404;
        strcpy(resp->status_msg, "Not Found");
        resp->body = strdup(
            "<!DOCTYPE html><html lang=\"zh-CN\">"
            "<head><meta charset=\"UTF-8\">"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">"
            "<title>404 Not Found</title>"
            "<style>"
            "body{font-family:Arial,sans-serif;text-align:center;padding:80px 20px;"
            "background:#f8f9fa;}"
            "h1{font-size:72px;color:#e74c3c;margin:0}"
            "p{font-size:18px;color:#666}"
            "a{color:#3498db}"
            "</style></head>"
            "<body><h1>404</h1>"
            "<p>The requested URL was not found on this server.</p>"
            "<p><a href=\"/\">Return to Home</a></p>"
            "</body></html>");
        return;
    }

    /* 检查是否为目录 */
    if (S_ISDIR(st.st_mode)) {
        /* 尝试查找索引文件 */
        char index_path[1024];
        snprintf(index_path, sizeof(index_path), "%s/%s",
                filepath, config->index_file);

        if (access(index_path, R_OK) == 0) {
            /* 重定向到索引文件路径（末尾加/） */
            strncpy(filepath, index_path, sizeof(filepath) - 1);
            filepath[sizeof(filepath) - 1] = '\0';
            if (stat(filepath, &st) != 0) {
                resp->status_code = 500;
                resp->body = strdup("<h1>500 Internal Server Error</h1>");
                return;
            }
            goto serve_file;
        }

        /* 检查是否启用目录列表 */
        if (config->enable_dir_listing) {
            /* 确保URI路径末尾有/ */
            char display_path[1024];
            strncpy(display_path, req->path, sizeof(display_path) - 1);

            char *listing = generate_dir_listing(filepath, display_path);
            if (listing != NULL) {
                resp->status_code = 200;
                strcpy(resp->status_msg, "OK");
                resp->body = listing;
                strcpy(resp->content_type, "text/html; charset=utf-8");
                return;
            }
        }

        /* 不允许目录列表 */
        resp->status_code = 403;
        strcpy(resp->status_msg, "Forbidden");
        resp->body = strdup(
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>403 Forbidden</title></head>"
            "<body><h1>403 Forbidden</h1>"
            "<p>Directory listing is disabled.</p>"
            "</body></html>");
        return;
    }

serve_file: {
    /* 检查是否为CGI脚本 */
    const char *ext = strrchr(filepath, '.');
    int is_cgi = 0;
    if (config->enable_cgi && ext != NULL) {
        /* 仅支持编译后的 .cgi 二进制程序（C语言编译生成） */
        if (strcmp(ext, ".cgi") == 0) {
            is_cgi = 1;
        }
    }

    if (is_cgi) {
        /* 执行CGI */
        if (execute_cgi(filepath, req, resp) != 0) {
            resp->status_code = 500;
            strcpy(resp->status_msg, "Internal Server Error");
            resp->body = strdup(
                "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
                "<title>500 Internal Server Error</title></head>"
                "<body><h1>500 Internal Server Error</h1>"
                "<p>CGI execution failed.</p></body></html>");
        }
        return;
    }

    /* 检查文件可读性 */
    if (access(filepath, R_OK) != 0) {
        resp->status_code = 403;
        strcpy(resp->status_msg, "Forbidden");
        resp->body = strdup(
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>403 Forbidden</title></head>"
            "<body><h1>403 Forbidden</h1></body></html>");
        return;
    }

    /* 读取并服务静态文件 */
    FILE *fp = fopen(filepath, "rb");
    if (fp == NULL) {
        resp->status_code = 500;
        strcpy(resp->status_msg, "Internal Server Error");
        resp->body = strdup(
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>500 Internal Server Error</title></head>"
            "<body><h1>500 Internal Server Error</h1></body></html>");
        return;
    }

    /* 获取文件大小 */
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    /* 大型文件限制检查 */
    if (file_size > 100 * 1024 * 1024) {  /* 100MB限制 */
        fclose(fp);
        resp->status_code = 413;
        strcpy(resp->status_msg, "Payload Too Large");
        resp->body = strdup(
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>413 Too Large</title></head>"
            "<body><h1>413 Payload Too Large</h1>"
            "<p>File exceeds maximum size limit.</p></body></html>");
        return;
    }

    /* 分配内存并读取文件 */
    resp->body = (char *)malloc(file_size + 1);
    if (resp->body == NULL) {
        fclose(fp);
        resp->status_code = 500;
        strcpy(resp->status_msg, "Internal Server Error");
        resp->body = strdup(
            "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
            "<title>500 Internal Server Error</title></head>"
            "<body><h1>500 Internal Server Error</h1>"
            "<p>Memory allocation failed.</p></body></html>");
        return;
    }

    size_t bytes_read = fread(resp->body, 1, file_size, fp);
    fclose(fp);
    resp->body[bytes_read] = '\0';
    resp->content_length = (int)bytes_read;

    /* 设置MIME类型 */
    strncpy(resp->content_type, http_get_mime_type(filepath),
            sizeof(resp->content_type) - 1);

    /* 设置Last-Modified头 */
    char last_modified[64];
    strftime(last_modified, sizeof(last_modified),
             "%a, %d %b %Y %H:%M:%S GMT", gmtime(&st.st_mtime));
    snprintf(resp->extra_headers, sizeof(resp->extra_headers),
             "Last-Modified: %s\r\n", last_modified);

    resp->status_code = 200;
    strcpy(resp->status_msg, "OK");
    }
}

/**
 * 处理单个客户端连接（工作线程入口）
 */
static void handle_connection(void *arg) {
    conn_ctx_t *ctx = (conn_ctx_t *)arg;
    char recv_buf[65536];    /* 64KB接收缓冲区 */
    char send_buf[131072];   /* 128KB发送缓冲区 */
    ssize_t recv_len;
    int keep_alive = 1;
    int request_count = 0;

    /* 设置接收超时 */
    struct timeval tv;
    tv.tv_sec = ctx->config->request_timeout;
    tv.tv_usec = 0;
    setsockopt(ctx->client_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    while (keep_alive && ctx->config->enable_keep_alive && request_count < 100) {
        /* 接收请求数据 */
        recv_len = recv(ctx->client_fd, recv_buf, sizeof(recv_buf) - 1, 0);

        if (recv_len <= 0) {
            if (recv_len < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                /* 超时，关闭连接 */
                break;
            }
            break;
        }

        recv_buf[recv_len] = '\0';
        request_count++;

        /* 获取客户端地址字符串 */
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &ctx->client_addr.sin_addr,
                 client_ip, sizeof(client_ip));

        LOG_INFO("Request from %s:%d - %zd bytes",
                 client_ip, ntohs(ctx->client_addr.sin_port), recv_len);

        /* 解析HTTP请求 */
        http_request_t req;
        http_response_t resp;
        http_request_init(&req);
        http_response_init(&resp);

        if (http_parse_request(&req, recv_buf, (int)recv_len) != 0) {
            /* 解析失败，返回400 */
            resp.status_code = 400;
            strcpy(resp.status_msg, "Bad Request");
            resp.body = strdup(
                "<!DOCTYPE html><html><head><meta charset=\"UTF-8\">"
                "<title>400 Bad Request</title></head>"
                "<body><h1>400 Bad Request</h1>"
                "<p>Your browser sent a request that this server "
                "could not understand.</p></body></html>");
            strcpy(resp.content_type, "text/html; charset=utf-8");
        } else {
            /* 记录请求 */
            const char *method_str = "UNKNOWN";
            switch (req.method) {
                case HTTP_GET:  method_str = "GET";  break;
                case HTTP_POST: method_str = "POST"; break;
                case HTTP_HEAD: method_str = "HEAD"; break;
                default: break;
            }
            LOG_INFO("%s %s from %s", method_str, req.path, client_ip);

            /* 设置Keep-Alive */
            if (ctx->config->enable_keep_alive && req.keep_alive) {
                resp.keep_alive = 1;
            }

            /* 处理请求 */
            handle_http_request(&req, &resp, ctx->config);
        }

        /* 构建并发送响应 */
        int send_len = http_build_response(&resp, send_buf, sizeof(send_buf));

        /* HEAD请求不发送body */
        if (req.method == HTTP_HEAD) {
            char *body_start = strstr(send_buf, "\r\n\r\n");
            if (body_start != NULL) {
                send_len = (int)(body_start + 4 - send_buf);
            }
        }

        ssize_t sent = send(ctx->client_fd, send_buf, send_len, MSG_NOSIGNAL);
        if (sent < 0) {
            LOG_ERROR("Failed to send response: %s", strerror(errno));
            keep_alive = 0;
        }

        LOG_INFO("Response: %d %s (%d bytes) to %s",
                 resp.status_code, resp.status_msg, send_len, client_ip);

        /* 检查是否需要保持连接 */
        if (!resp.keep_alive || !req.keep_alive) {
            keep_alive = 0;
        }

        /* 清理 */
        http_request_free(&req);
        http_response_free(&resp);
    }

    close(ctx->client_fd);
    free(ctx);
    LOG_DEBUG("Connection closed, requests handled: %d", request_count);
}

int server_run(http_server_t *server) {
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);

    LOG_INFO("Server is listening on port %d...", server->config.port);
    printf("\n  LightHTTP Server is running!\n");
    printf("  ➜ Local:   http://localhost:%d\n", server->config.port);
    printf("  ➜ Press Ctrl+C to stop\n\n");

    while (server->running) {
        /* 限流：检查当前连接数 */
        pthread_mutex_lock(&server->conn_mutex);
        if (server->conn_count >= server->config.max_connections) {
            pthread_mutex_unlock(&server->conn_mutex);
            usleep(10000);  /* 等待10ms */
            continue;
        }
        pthread_mutex_unlock(&server->conn_mutex);

        /* 接受新连接 */
        int client_fd = accept(server->listen_fd,
                              (struct sockaddr *)&client_addr, &addr_len);

        if (client_fd < 0) {
            if (errno == EINTR) {
                /* 被信号中断，检查是否应该退出 */
                if (!server->running) break;
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            LOG_ERROR("accept failed: %s", strerror(errno));
            continue;
        }

        /* 设置socket选项 */
        set_socket_options(client_fd);

        /* 创建连接上下文 */
        conn_ctx_t *ctx = (conn_ctx_t *)malloc(sizeof(conn_ctx_t));
        if (ctx == NULL) {
            LOG_ERROR("Failed to allocate connection context");
            close(client_fd);
            continue;
        }

        ctx->client_fd = client_fd;
        ctx->config = &server->config;
        ctx->keep_alive = server->config.enable_keep_alive;
        memcpy(&ctx->client_addr, &client_addr, sizeof(client_addr));

        /* 更新连接计数 */
        pthread_mutex_lock(&server->conn_mutex);
        server->conn_count++;
        pthread_mutex_unlock(&server->conn_mutex);

        /* 将连接处理任务提交到线程池 */
        if (thread_pool_add_task(server->pool, handle_connection,
                                (void *)ctx) != 0) {
            LOG_ERROR("Failed to add task to thread pool");
            close(client_fd);
            free(ctx);
            pthread_mutex_lock(&server->conn_mutex);
            server->conn_count--;
            pthread_mutex_unlock(&server->conn_mutex);
        }
    }

    return 0;
}

void server_stop(http_server_t *server) {
    server->running = 0;
    /* 关闭监听socket以中断accept阻塞 */
    if (server->listen_fd >= 0) {
        shutdown(server->listen_fd, SHUT_RDWR);
    }
}

void server_cleanup(http_server_t *server) {
    LOG_INFO("Cleaning up server resources...");

    /* 关闭监听socket */
    if (server->listen_fd >= 0) {
        close(server->listen_fd);
        server->listen_fd = -1;
    }

    /* 销毁线程池 */
    if (server->pool != NULL) {
        thread_pool_destroy(server->pool);
        server->pool = NULL;
    }

    /* 销毁连接计数锁 */
    pthread_mutex_destroy(&server->conn_mutex);

    /* 关闭日志 */
    logger_close();

    printf("Server stopped.\n");
}
