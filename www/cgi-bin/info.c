/*
 * LightHTTP - System Info CGI Program (C语言实现)
 * 编译: gcc -o info.cgi info.c
 * 功能: 读取 /proc 文件系统，展示Linux系统实时信息
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/utsname.h>
#include <sys/sysinfo.h>

/* 读取 /proc 文件的一行内容 */
static int read_proc_line(const char *filepath, char *buf, size_t size) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) return -1;
    if (!fgets(buf, (int)size, fp)) {
        fclose(fp);
        return -1;
    }
    /* 去除换行符 */
    size_t len = strlen(buf);
    if (len > 0 && buf[len-1] == '\n') buf[len-1] = '\0';
    fclose(fp);
    return 0;
}

int main(void) {
    char line[1024];
    char buf[4096];
    struct utsname un;
    struct sysinfo si;
    time_t now = time(NULL);
    char time_buf[64];

    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", localtime(&now));

    /* 获取系统信息 */
    uname(&un);
    sysinfo(&si);

    /* 读取各种 /proc 信息 */
    char cpu_model[256]  = "Unknown";
    char mem_total[64]   = "Unknown";
    char mem_free[64]    = "Unknown";
    char disk_info[128]  = "Unknown";
    int  process_count   = 0;

    /* CPU型号 */
    if (read_proc_line("/proc/cpuinfo", line, sizeof(line)) == 0) {
        /* 第一行可能是空行，尝试读第二行 */
        FILE *fp = fopen("/proc/cpuinfo", "r");
        if (fp) {
            while (fgets(line, sizeof(line), fp)) {
                if (strstr(line, "model name")) {
                    char *colon = strchr(line, ':');
                    if (colon) {
                        char *val = colon + 1;
                        while (*val == ' ' || *val == '\t') val++;
                        size_t len = strlen(val);
                        if (len > 0 && val[len-1] == '\n') val[len-1] = '\0';
                        strncpy(cpu_model, val, sizeof(cpu_model) - 1);
                    }
                    break;
                }
            }
            fclose(fp);
        }
    }

    /* 内存信息 */
    char mem_total_raw[64] = "0", mem_avail_raw[64] = "0";
    FILE *fp = fopen("/proc/meminfo", "r");
    if (fp) {
        while (fgets(line, sizeof(line), fp)) {
            if (strstr(line, "MemTotal:")) {
                sscanf(line, "MemTotal: %63s", mem_total_raw);
            }
            if (strstr(line, "MemAvailable:")) {
                sscanf(line, "MemAvailable: %63s", mem_avail_raw);
            }
        }
        fclose(fp);
    }
    snprintf(mem_total, sizeof(mem_total), "%s kB", mem_total_raw);
    snprintf(mem_free, sizeof(mem_free), "%s kB", mem_avail_raw);

    /* 磁盘信息：/proc/mounts 或使用 statfs... 简化处理 */
    strcpy(disk_info, "See 'df -h' command");

    /* 进程数：统计 /proc 下数字目录 */
    fp = popen("ls -d /proc/[0-9]* 2>/dev/null | wc -l", "r");
    if (fp) {
        if (fgets(line, sizeof(line), fp)) {
            process_count = atoi(line);
        }
        pclose(fp);
    }

    /* 运行时间 */
    long uptime_sec = si.uptime;
    int days  = (int)(uptime_sec / 86400);
    int hours = (int)((uptime_sec % 86400) / 3600);
    int mins  = (int)((uptime_sec % 3600) / 60);

    /* 负载 */
    double load[3];
    if (getloadavg(load, 3) != -1) {
        snprintf(buf, sizeof(buf), "%.2f, %.2f, %.2f", load[0], load[1], load[2]);
    } else {
        strcpy(buf, "N/A");
    }

    /* 输出HTTP头部 */
    printf("Content-Type: text/html; charset=utf-8\r\n");
    printf("\r\n");

    /* 输出HTML */
    printf("<!DOCTYPE html>\n"
           "<html lang=\"zh-CN\">\n"
           "<head>\n"
           "<meta charset=\"UTF-8\">\n"
           "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
           "<title>System Info - LightHTTP CGI (C)</title>\n"
           "<style>\n"
           "*{margin:0;padding:0;box-sizing:border-box}\n"
           "body{font-family:'Segoe UI',Tahoma,Geneva,Verdana,sans-serif;"
           "background:linear-gradient(135deg,#2c3e50 0%%,#3498db 100%%);"
           "min-height:100vh;padding:20px}\n"
           ".container{max-width:800px;margin:0 auto;"
           "background:white;border-radius:12px;"
           "box-shadow:0 10px 40px rgba(0,0,0,0.3);padding:40px}\n"
           "h1{color:#2c3e50;margin-bottom:8px}\n"
           ".subtitle{color:#7f8c8d;margin-bottom:24px}\n"
           "table{width:100%%;border-collapse:collapse;margin:16px 0}\n"
           "th{background:#2c3e50;color:white;padding:10px 14px;text-align:left;width:30%%}\n"
           "td{padding:10px 14px;border-bottom:1px solid #eee}\n"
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
           "<h1>🐧 Linux系统信息 <span class=\"badge\">C Language</span></h1>\n"
           "<p class=\"subtitle\">通过纯C语言CGI程序动态生成（读取 /proc 文件系统）</p>\n");

    /* 系统概览 */
    printf("<h2>系统概览</h2>\n"
           "<table>\n"
           "<tr><th>主机名</th><td>%s</td></tr>\n"
           "<tr><th>操作系统</th><td>%s</td></tr>\n"
           "<tr><th>内核版本</th><td>%s</td></tr>\n"
           "<tr><th>架构</th><td>%s</td></tr>\n"
           "<tr><th>运行时间</th><td>%d天 %d小时 %d分钟</td></tr>\n"
           "<tr><th>系统负载(1/5/15min)</th><td>%s</td></tr>\n"
           "<tr><th>当前时间</th><td>%s</td></tr>\n"
           "</table>\n",
           un.nodename, un.sysname, un.release, un.machine,
           days, hours, mins, buf, time_buf);

    /* 硬件信息 */
    printf("<h2>硬件信息</h2>\n"
           "<table>\n"
           "<tr><th>CPU</th><td>%s</td></tr>\n"
           "<tr><th>总内存</th><td>%s</td></tr>\n"
           "<tr><th>可用内存</th><td>%s</td></tr>\n"
           "<tr><th>总交换空间</th><td>%lu kB</td></tr>\n"
           "<tr><th>磁盘信息</th><td>%s</td></tr>\n"
           "</table>\n",
           cpu_model, mem_total, mem_free,
           (unsigned long)(si.totalswap / 1024), disk_info);

    /* 进程信息 */
    printf("<h2>进程信息</h2>\n"
           "<table>\n"
           "<tr><th>进程总数</th><td>%d</td></tr>\n"
           "<tr><th>Web服务器</th><td>LightHTTP/1.0 (纯C实现)</td></tr>\n"
           "<tr><th>CGI程序语言</th><td><strong>C (gcc)</strong></td></tr>\n"
           "<tr><th>CGI协议</th><td>RFC 3875 - CGI/1.1</td></tr>\n"
           "</table>\n", process_count);

    printf("<div class=\"footer\">\n"
           "<p>LightHTTP CGI Demo — 纯C语言实现（编译自 info.c）</p>\n"
           "<p>数据来源：/proc/cpuinfo, /proc/meminfo, uname(), sysinfo()</p>\n"
           "<p><a href=\"/\">← 返回首页</a></p>\n"
           "</div>\n"
           "</div>\n"
           "</body>\n</html>\n");

    return 0;
}
