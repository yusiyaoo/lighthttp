/*
 * LightHTTP - CGI Test Program (C语言实现)
 * 编译: gcc -o test.cgi test.c
 * 功能: 演示CGI环境变量读取、GET参数解析、动态HTML生成
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* URL解码函数 */
static void url_decode(char *dst, const char *src) {
    char a, b;
    while (*src) {
        if (*src == '%' && src[1] && src[2]) {
            a = src[1]; b = src[2];
            *dst = (char)(((a >= 'a') ? (a - 'a' + 10) : (a >= 'A') ? (a - 'A' + 10) : (a - '0')) << 4 |
                          ((b >= 'a') ? (b - 'a' + 10) : (b >= 'A') ? (b - 'A' + 10) : (b - '0')));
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

/* HTML实体转义 */
static void html_escape(const char *src, char *dst, size_t dst_size) {
    size_t j = 0;
    for (size_t i = 0; src[i] && j < dst_size - 8; i++) {
        switch (src[i]) {
            case '<':  memcpy(dst + j, "&lt;", 4);   j += 4; break;
            case '>':  memcpy(dst + j, "&gt;", 4);   j += 4; break;
            case '&':  memcpy(dst + j, "&amp;", 5);  j += 5; break;
            case '"':  memcpy(dst + j, "&quot;", 6); j += 6; break;
            default:   dst[j++] = src[i]; break;
        }
    }
    dst[j] = '\0';
}

/* 解析查询参数，提取指定key的值 */
static void get_param(const char *query, const char *key, char *value, size_t size) {
    const char *pos = query;
    char key_buf[128];
    value[0] = '\0';

    while (pos && *pos) {
        /* 提取 key=value 对 */
        const char *eq = strchr(pos, '=');
        if (!eq) break;

        size_t klen = (size_t)(eq - pos);
        if (klen >= sizeof(key_buf)) klen = sizeof(key_buf) - 1;
        strncpy(key_buf, pos, klen);
        key_buf[klen] = '\0';

        const char *val_start = eq + 1;
        const char *amp = strchr(val_start, '&');
        size_t vlen;
        if (amp) {
            vlen = (size_t)(amp - val_start);
            pos = amp + 1;
        } else {
            vlen = strlen(val_start);
            pos = NULL;
        }

        if (strcmp(key_buf, key) == 0) {
            if (vlen >= size) vlen = size - 1;
            strncpy(value, val_start, vlen);
            value[vlen] = '\0';
            return;
        }
    }
}

int main(void) {
    const char *method      = getenv("REQUEST_METHOD");
    const char *query_str   = getenv("QUERY_STRING");
    const char *script_name = getenv("SCRIPT_NAME");
    const char *server_proto= getenv("SERVER_PROTOCOL");
    const char *remote_addr = getenv("REMOTE_ADDR");
    const char *gateway     = getenv("GATEWAY_INTERFACE");
    const char *server_port = getenv("SERVER_PORT");
    time_t now = time(NULL);
    char time_buf[64];
    char name_buf[128] = "Guest";
    char safe_name[256];

    if (!method)      method      = "UNKNOWN";
    if (!query_str)   query_str   = "";
    if (!script_name) script_name = "";
    if (!server_proto)server_proto= "HTTP/1.0";
    if (!remote_addr) remote_addr = "unknown";
    if (!gateway)     gateway     = "CGI/1.1";
    if (!server_port) server_port = "8080";

    /* 解析 name 参数 */
    get_param(query_str, "name", name_buf, sizeof(name_buf));
    url_decode(name_buf, name_buf);
    if (name_buf[0] == '\0') strcpy(name_buf, "Guest");

    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", localtime(&now));

    /* 输出HTTP头部 */
    printf("Content-Type: text/html; charset=utf-8\r\n");
    printf("\r\n");

    /* 输出HTML页面 */
    printf("<!DOCTYPE html>\n"
           "<html lang=\"zh-CN\">\n"
           "<head>\n"
           "<meta charset=\"UTF-8\">\n"
           "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
           "<title>CGI Test - LightHTTP (C)</title>\n"
           "<style>\n"
           "*{margin:0;padding:0;box-sizing:border-box}\n"
           "body{font-family:'Segoe UI',Tahoma,Geneva,Verdana,sans-serif;"
           "background:linear-gradient(135deg,#89f7fe 0%%,#66a6ff 100%%);"
           "min-height:100vh;padding:20px}\n"
           ".container{max-width:800px;margin:0 auto;"
           "background:white;border-radius:12px;"
           "box-shadow:0 10px 40px rgba(0,0,0,0.2);padding:40px}\n"
           "h1{color:#2c3e50;margin-bottom:8px}\n"
           ".greeting{background:#e8f4fd;padding:20px;border-radius:8px;"
           "margin:20px 0;font-size:1.2em;text-align:center;"
           "border-left:4px solid #3498db}\n"
           "table{width:100%%;border-collapse:collapse;margin:16px 0}\n"
           "th{background:#2c3e50;color:white;padding:10px;text-align:left}\n"
           "td{padding:10px;border-bottom:1px solid #eee}\n"
           "tr:hover td{background:#f8f9fa}\n"
           ".footer{margin-top:24px;padding-top:16px;"
           "border-top:1px solid #eee;text-align:center;color:#999}\n"
           "a{color:#3498db}\n"
           ".badge{display:inline-block;background:#27ae60;color:white;"
           "padding:2px 10px;border-radius:12px;font-size:0.8em}\n"
           "</style>\n"
           "</head>\n"
           "<body>\n"
           "<div class=\"container\">\n"
           "<h1>🔧 CGI脚本测试 <span class=\"badge\">C Language</span></h1>\n");

    /* 问候语 */
    html_escape(name_buf, safe_name, sizeof(safe_name));
    printf("<div class=\"greeting\">\n"
           "👋 你好，<strong>%s</strong>！欢迎来到CGI动态页面。<br>\n"
           "<small>本页面由纯C语言CGI程序动态生成</small>\n"
           "</div>\n", safe_name);

    /* CGI环境变量 */
    printf("<h2>CGI环境变量</h2>\n"
           "<table>\n"
           "<tr><th>变量名</th><th>值</th></tr>\n"
           "<tr><td>REQUEST_METHOD</td><td>%s</td></tr>\n"
           "<tr><td>QUERY_STRING</td><td>%s</td></tr>\n"
           "<tr><td>SCRIPT_NAME</td><td>%s</td></tr>\n"
           "<tr><td>SERVER_PROTOCOL</td><td>%s</td></tr>\n"
           "<tr><td>REMOTE_ADDR</td><td>%s</td></tr>\n"
           "<tr><td>GATEWAY_INTERFACE</td><td>%s</td></tr>\n"
           "<tr><td>SERVER_PORT</td><td>%s</td></tr>\n"
           "</table>\n",
           method, query_str, script_name, server_proto,
           remote_addr, gateway, server_port);

    /* 服务器信息 */
    printf("<h2>服务器信息</h2>\n"
           "<table>\n"
           "<tr><td>当前时间</td><td>%s</td></tr>\n"
           "<tr><td>CGI程序语言</td><td><strong>C (gcc)</strong></td></tr>\n"
           "<tr><td>Web服务器</td><td>LightHTTP/1.0 (C)</td></tr>\n"
           "</table>\n", time_buf);

    /* GET参数表 */
    printf("<h2>GET参数</h2>\n"
           "<table>\n"
           "<tr><th>参数名</th><th>值</th></tr>\n");
    if (query_str[0] != '\0') {
        /* 解析所有参数 */
        char qs[2048];
        strncpy(qs, query_str, sizeof(qs) - 1);
        qs[sizeof(qs) - 1] = '\0';
        char *saveptr;
        char *pair = strtok_r(qs, "&", &saveptr);
        while (pair) {
            char *eq = strchr(pair, '=');
            if (eq) {
                *eq = '\0';
                char decoded_key[256], decoded_val[256];
                char escaped_key[512], escaped_val[512];
                url_decode(decoded_key, pair);
                url_decode(decoded_val, eq + 1);
                html_escape(decoded_key, escaped_key, sizeof(escaped_key));
                html_escape(decoded_val, escaped_val, sizeof(escaped_val));
                printf("<tr><td>%s</td><td>%s</td></tr>\n",
                       escaped_key, escaped_val);
            }
            pair = strtok_r(NULL, "&", &saveptr);
        }
    } else {
        printf("<tr><td colspan=\"2\">无参数</td></tr>\n");
    }
    printf("</table>\n");

    /* 测试表单 */
    printf("<h2>测试表单</h2>\n"
           "<form method=\"get\" action=\"test.cgi\" style=\"margin:16px 0;\">\n"
           "<input type=\"text\" name=\"name\" placeholder=\"输入名字\"\n"
           "style=\"padding:10px;border:2px solid #ddd;border-radius:6px;"
           "width:60%%;font-size:1em;\">\n"
           "<button type=\"submit\"\n"
           "style=\"padding:10px 24px;background:#3498db;color:white;"
           "border:none;border-radius:6px;cursor:pointer;font-size:1em;\">\n"
           "提交\n</button>\n</form>\n");

    printf("<div class=\"footer\">\n"
           "<p>LightHTTP CGI Demo — 纯C语言实现</p>\n"
           "<p>本程序编译自 test.c，由LightHTTP服务器通过CGI协议执行</p>\n"
           "<p><a href=\"/\">← 返回首页</a></p>\n"
           "</div>\n"
           "</div>\n"
           "</body>\n</html>\n");

    return 0;
}
