#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>
#include "http.h"

/* MIME类型映射表 */
static const mime_map_t mime_map[] = {
    { ".html",    "text/html; charset=utf-8" },
    { ".htm",     "text/html; charset=utf-8" },
    { ".css",     "text/css; charset=utf-8" },
    { ".js",      "application/javascript; charset=utf-8" },
    { ".json",    "application/json; charset=utf-8" },
    { ".xml",     "application/xml; charset=utf-8" },
    { ".txt",     "text/plain; charset=utf-8" },
    { ".pdf",     "application/pdf" },
    { ".jpg",     "image/jpeg" },
    { ".jpeg",    "image/jpeg" },
    { ".png",     "image/png" },
    { ".gif",     "image/gif" },
    { ".svg",     "image/svg+xml" },
    { ".ico",     "image/x-icon" },
    { ".bmp",     "image/bmp" },
    { ".webp",    "image/webp" },
    { ".mp3",     "audio/mpeg" },
    { ".wav",     "audio/wav" },
    { ".ogg",     "audio/ogg" },
    { ".mp4",     "video/mp4" },
    { ".webm",    "video/webm" },
    { ".zip",     "application/zip" },
    { ".tar",     "application/x-tar" },
    { ".gz",      "application/gzip" },
    { ".bz2",     "application/x-bzip2" },
    { ".7z",      "application/x-7z-compressed" },
    { ".c",       "text/plain; charset=utf-8" },
    { ".h",       "text/plain; charset=utf-8" },
    { ".cpp",     "text/plain; charset=utf-8" },
    { ".py",      "text/plain; charset=utf-8" },
    { ".sh",      "text/plain; charset=utf-8" },
    { ".md",      "text/markdown; charset=utf-8" },
    { NULL,       "application/octet-stream" }
};

/* HTTP状态码描述表 */
static const struct {
    int code;
    const char *msg;
} status_msgs[] = {
    { 200, "OK" },
    { 201, "Created" },
    { 204, "No Content" },
    { 301, "Moved Permanently" },
    { 302, "Found" },
    { 304, "Not Modified" },
    { 400, "Bad Request" },
    { 403, "Forbidden" },
    { 404, "Not Found" },
    { 405, "Method Not Allowed" },
    { 408, "Request Timeout" },
    { 413, "Payload Too Large" },
    { 414, "URI Too Long" },
    { 500, "Internal Server Error" },
    { 501, "Not Implemented" },
    { 503, "Service Unavailable" },
    { 505, "HTTP Version Not Supported" },
    { 0, NULL }
};

void http_request_init(http_request_t *req) {
    memset(req, 0, sizeof(http_request_t));
    req->method = HTTP_UNKNOWN;
    req->keep_alive = 0;
    strcpy(req->version, "HTTP/1.0");
}

/* URL解码: %XX -> 字符 */
static void url_decode(char *dst, const char *src) {
    char a, b;
    while (*src) {
        if (*src == '%' && isxdigit((unsigned char)*(src + 1)) &&
            isxdigit((unsigned char)*(src + 2))) {
            a = (char)tolower((unsigned char)*(src + 1));
            b = (char)tolower((unsigned char)*(src + 2));
            *dst = (char)(((a >= 'a') ? (a - 'a' + 10) : (a - '0')) << 4 |
                          ((b >= 'a') ? (b - 'a' + 10) : (b - '0')));
            src += 3;
        } else if (*src == '+') {
            *dst = ' ';
            src++;
        } else {
            *dst = *src++;
        }
        dst++;
    }
    *dst = '\0';
}

int http_parse_request(http_request_t *req, const char *raw_data, int data_len) {
    char *buf, *saveptr, *line;
    int header_len;

    if (req == NULL || raw_data == NULL || data_len <= 0) {
        return -1;
    }

    /* 分配可修改的缓冲区 */
    buf = (char *)malloc(data_len + 1);
    if (buf == NULL) return -1;
    memcpy(buf, raw_data, data_len);
    buf[data_len] = '\0';

    /* 查找头部结束位置 (\r\n\r\n) */
    char *body_start = strstr(buf, "\r\n\r\n");
    if (body_start != NULL) {
        header_len = (int)(body_start - buf);
        body_start += 4;  /* 跳过\r\n\r\n */
    } else {
        /* 尝试只有\n\n */
        body_start = strstr(buf, "\n\n");
        if (body_start != NULL) {
            header_len = (int)(body_start - buf);
            body_start += 2;
        } else {
            header_len = data_len;
            body_start = buf + data_len;
        }
    }

    /* 解析请求行 */
    line = strtok_r(buf, "\r\n", &saveptr);
    (void)header_len;  /* 已计算但无需显式使用 */
    if (line == NULL) {
        free(buf);
        return -1;
    }

    /* 解析: METHOD PATH VERSION */
    char method_str[16] = {0};
    char raw_path[1024] = {0};
    char version_str[16] = {0};

    if (sscanf(line, "%15s %1023s %15s", method_str, raw_path, version_str) < 2) {
        free(buf);
        return -1;
    }

    /* 解析方法 */
    if (strcasecmp(method_str, "GET") == 0) {
        req->method = HTTP_GET;
    } else if (strcasecmp(method_str, "POST") == 0) {
        req->method = HTTP_POST;
    } else if (strcasecmp(method_str, "HEAD") == 0) {
        req->method = HTTP_HEAD;
    } else {
        req->method = HTTP_UNKNOWN;
    }

    /* 保存版本 */
    if (version_str[0] != '\0') {
        strncpy(req->version, version_str, sizeof(req->version) - 1);
    }

    /* 分离路径和查询字符串 */
    char *qmark = strchr(raw_path, '?');
    if (qmark != NULL) {
        *qmark = '\0';
        strncpy(req->query_string, qmark + 1, sizeof(req->query_string) - 1);
    }

    /* URL解码路径 */
    url_decode(req->path, raw_path);

    /* 路径安全检查：防止目录遍历攻击 */
    char safe_path[1024];
    char *sp = safe_path;
    const char *rp = req->path;
    while (*rp) {
        /* 跳过连续的/ */
        while (*rp == '/') rp++;
        /* 处理 .. */
        if (strncmp(rp, "..", 2) == 0 && (rp[2] == '/' || rp[2] == '\0')) {
            /* 回退到上一个/ */
            while (sp > safe_path && *(sp - 1) != '/') sp--;
            if (sp > safe_path) sp--;  /* 跳过/ */
            rp += 2;
            continue;
        }
        if (sp > safe_path && *(sp - 1) != '/') {
            *sp++ = '/';
        }
        while (*rp && *rp != '/') {
            *sp++ = *rp++;
        }
    }
    *sp = '\0';
    if (safe_path[0] == '\0') {
        strcpy(safe_path, "/");
    }
    /* 确保路径以 / 开头 */
    if (safe_path[0] != '/') {
        size_t slen = strlen(safe_path);
        if (slen + 1 < sizeof(safe_path)) {
            memmove(safe_path + 1, safe_path, slen + 1);
            safe_path[0] = '/';
        }
    }
    strncpy(req->path, safe_path, sizeof(req->path) - 1);
    req->path[sizeof(req->path) - 1] = '\0';

    /* 解析头部字段 */
    while ((line = strtok_r(NULL, "\r\n", &saveptr)) != NULL) {
        if (line[0] == '\0') break;  /* 空行表示头部结束 */

        char *colon = strchr(line, ':');
        if (colon == NULL) continue;

        *colon = '\0';
        char *header_value = colon + 1;
        while (*header_value == ' ') header_value++;

        if (strcasecmp(line, "Host") == 0) {
            strncpy(req->host, header_value, sizeof(req->host) - 1);
            req->host[sizeof(req->host) - 1] = '\0';
        } else if (strcasecmp(line, "Content-Type") == 0) {
            strncpy(req->content_type, header_value, sizeof(req->content_type) - 1);
            req->content_type[sizeof(req->content_type) - 1] = '\0';
        } else if (strcasecmp(line, "Content-Length") == 0) {
            req->content_length = atoi(header_value);
        } else if (strcasecmp(line, "User-Agent") == 0) {
            strncpy(req->user_agent, header_value, sizeof(req->user_agent) - 1);
            req->user_agent[sizeof(req->user_agent) - 1] = '\0';
        } else if (strcasecmp(line, "Connection") == 0) {
            if (strcasecmp(header_value, "keep-alive") == 0) {
                req->keep_alive = 1;
            }
        }
    }

    /* 解析请求体 (POST方法) */
    if (req->method == HTTP_POST && req->content_length > 0 &&
        body_start < buf + data_len) {
        int remaining = (int)(buf + data_len - body_start);
        int body_len = (req->content_length < remaining) ?
                       req->content_length : remaining;
        if (body_len > 0) {
            req->body = (char *)malloc(body_len + 1);
            if (req->body != NULL) {
                memcpy(req->body, body_start, body_len);
                req->body[body_len] = '\0';
                req->body_size = body_len;
            }
        }
    }

    free(buf);
    return 0;
}

void http_response_init(http_response_t *resp) {
    memset(resp, 0, sizeof(http_response_t));
    resp->status_code = 200;
    strcpy(resp->status_msg, "OK");
    strcpy(resp->content_type, "text/html; charset=utf-8");
    resp->keep_alive = 0;
    resp->extra_headers[0] = '\0';
}

int http_build_response(const http_response_t *resp, char *buf, int buf_size) {
    int offset = 0;
    time_t now;
    char date_str[64];

    /* 生成Date头 */
    now = time(NULL);
    strftime(date_str, sizeof(date_str),
             "%a, %d %b %Y %H:%M:%S GMT", gmtime(&now));

    /* 状态行 */
    offset += snprintf(buf + offset, buf_size - offset,
                       "HTTP/1.1 %d %s\r\n", resp->status_code, resp->status_msg);

    /* Server头 */
    offset += snprintf(buf + offset, buf_size - offset,
                       "Server: LightHTTP/1.0\r\n");

    /* Date头 */
    offset += snprintf(buf + offset, buf_size - offset,
                       "Date: %s\r\n", date_str);

    /* Content-Type */
    if (resp->content_type[0] != '\0') {
        offset += snprintf(buf + offset, buf_size - offset,
                          "Content-Type: %s\r\n", resp->content_type);
    }

    /* Content-Length */
    if (resp->body != NULL || resp->content_length > 0) {
        int cl = resp->content_length;
        if (resp->body != NULL && cl == 0) {
            cl = (int)strlen(resp->body);
        }
        offset += snprintf(buf + offset, buf_size - offset,
                          "Content-Length: %d\r\n", cl);
    }

    /* Connection */
    if (resp->keep_alive) {
        offset += snprintf(buf + offset, buf_size - offset,
                          "Connection: keep-alive\r\n");
        offset += snprintf(buf + offset, buf_size - offset,
                          "Keep-Alive: timeout=5\r\n");
    } else {
        offset += snprintf(buf + offset, buf_size - offset,
                          "Connection: close\r\n");
    }

    /* 额外头部 */
    if (resp->extra_headers[0] != '\0') {
        offset += snprintf(buf + offset, buf_size - offset,
                          "%s", resp->extra_headers);
    }

    /* 头部结束 */
    offset += snprintf(buf + offset, buf_size - offset, "\r\n");

    /* 响应体 */
    if (resp->body != NULL) {
        int body_len = resp->content_length;
        if (body_len <= 0) {
            body_len = (int)strlen(resp->body);
        }
        int remaining = buf_size - offset;
        if (body_len > 0 && body_len < remaining) {
            memcpy(buf + offset, resp->body, body_len);
            offset += body_len;
        }
    }

    return offset;
}

const char *http_get_mime_type(const char *filepath) {
    const char *ext = strrchr(filepath, '.');
    if (ext == NULL) {
        return "application/octet-stream";
    }

    for (int i = 0; mime_map[i].ext != NULL; i++) {
        if (strcasecmp(ext, mime_map[i].ext) == 0) {
            return mime_map[i].mime_type;
        }
    }
    /* 返回默认MIME类型 */
    return mime_map[sizeof(mime_map) / sizeof(mime_map[0]) - 2].mime_type;
}

const char *http_get_status_msg(int code) {
    for (int i = 0; status_msgs[i].msg != NULL; i++) {
        if (status_msgs[i].code == code) {
            return status_msgs[i].msg;
        }
    }
    return "Unknown";
}

void http_request_free(http_request_t *req) {
    if (req->body) {
        free(req->body);
        req->body = NULL;
    }
}

void http_response_free(http_response_t *resp) {
    if (resp->body) {
        free(resp->body);
        resp->body = NULL;
    }
}
