# LightHTTP - 高性能多线程HTTP服务器

## Linux程序设计课程大作业

---

## 一、项目简介

LightHTTP 是一个基于 C 语言开发的轻量级、高性能 HTTP Web 服务器。项目采用多线程架构和线程池技术，支持 HTTP/1.1 协议、静态文件服务、目录浏览、CGI 动态脚本执行等功能。该项目综合运用了 Linux 系统编程、网络编程、多线程编程、文件 I/O 和进程管理等核心知识点，具有较高的完整性和实用性。

### 主要功能

| 功能 | 说明 |
|------|------|
| HTTP/1.1 协议 | 完整支持 GET、POST、HEAD 请求方法 |
| 多线程架构 | 基于线程池的并发处理模型 |
| 静态文件服务 | 自动识别 30+ 种 MIME 类型 |
| 目录浏览 | 美观的 HTML 目录列表页面 |
| CGI 支持 | 支持纯C语言编译的CGI二进制程序 |
| 日志系统 | 分级日志（DEBUG/INFO/WARN/ERROR/FATAL） |
| 安全防护 | 防目录遍历攻击、路径安全解析 |
| 灵活配置 | 配置文件 + 命令行参数双重配置 |
| Keep-Alive | HTTP 长连接支持，减少连接开销 |

---

## 二、系统设计

### 2.1 整体架构

```
┌──────────────────────────────────────────────────┐
│                    main.c                        │
│              (入口 + 配置 + 启动)                  │
└──────────────────┬───────────────────────────────┘
                   │
┌──────────────────▼───────────────────────────────┐
│                  server.c                        │
│     (监听socket + accept循环 + 请求分发)            │
└────────┬─────────────────────────────┬───────────┘
         │                             │
┌────────▼──────────┐     ┌────────────▼──────────┐
│   thread_pool.c   │     │       http.c          │
│  (工作线程池)       │     │  (HTTP解析/构建/MIME)  │
└────────┬──────────┘     └────────────┬──────────┘
         │                             │
         │              ┌──────────────▼───────────┐
         │              │    文件服务 / CGI 执行     │
         │              └──────────────────────────┘
         │
┌────────▼──────────┐     ┌───────────────────────┐
│    logger.c       │     │      config.c         │
│   (日志系统)       │     │    (配置解析)           │
└───────────────────┘     └───────────────────────┘
```

### 2.2 模块设计

#### （1）线程池模块 (thread_pool.c)
- **数据结构**：基于链表的任务队列，每个任务包含函数指针和参数
- **同步机制**：使用 `pthread_mutex_t` 保护任务队列，`pthread_cond_t` 实现工作线程的等待/唤醒
- **设计优势**：线程预创建，避免频繁创建/销毁线程的开销；任务队列解耦请求接收和请求处理

#### （2）HTTP协议模块 (http.c)
- **请求解析**：使用 `strtok_r` 解析 HTTP 请求行、头部字段和请求体
- **URL解码**：支持 `%XX` 格式的URL解码和路径规范化
- **安全防护**：过滤 `..` 路径，防止目录遍历攻击；使用 `realpath` 验证文件路径
- **MIME映射**：静态映射表支持 30+ 种文件扩展名的 Content-Type 识别

#### （3）服务器核心模块 (server.c)
- **Socket编程**：使用标准 BSD Socket API（socket/bind/listen/accept）
- **非阻塞I/O**：支持 socket 选项配置（SO_REUSEADDR、TCP_NODELAY）
- **CGI执行**：通过 `fork+exec` 创建子进程，管道通信传递标准输入输出
- **信号处理**：`sigaction` 注册 SIGINT/SIGTERM（优雅退出）、SIGCHLD（回收子进程）、SIGPIPE（忽略）

#### （4）日志系统模块 (logger.c)
- **分级日志**：支持 DEBUG/INFO/WARN/ERROR/FATAL 五级日志
- **线程安全**：`pthread_mutex_t` 保护日志写入
- **灵活输出**：支持文件输出和控制台输出

#### （5）配置解析模块 (config.c)
- **格式**：简单的 `key = value` 格式，支持 `#` 注释
- **灵活性**：提供合理默认值，配置文件可选
- **验证**：命令行参数可覆盖配置项

### 2.3 数据流

```
客户端请求
    │
    ▼
[accept() 接受连接]
    │
    ▼
[创建 conn_ctx_t] ──► [提交到线程池任务队列]
    │
    ▼
[工作线程取出任务]
    │
    ▼
[recv() 接收HTTP请求]
    │
    ▼
[http_parse_request() 解析]
    │
    ├──► 静态文件 ──► 读取文件 ──► http_build_response()
    │
    ├──► CGI脚本  ──► fork/exec ──► 读取输出 ──► http_build_response()
    │
    └──► 目录     ──► generate_dir_listing() ──► http_build_response()
    │
    ▼
[send() 发送HTTP响应]
    │
    ▼
[Keep-Alive?] ──Yes──► 继续接收下一个请求
    │
    No
    │
    ▼
[close() 关闭连接]
```

### 2.4 关键技术点

| 技术点 | 应用位置 | 说明 |
|--------|----------|------|
| 多线程同步 | thread_pool.c | mutex + condition variable |
| TCP Socket | server.c | socket/bind/listen/accept |
| 文件I/O | server.c | fopen/fread/stat |
| 进程管理 | server.c | fork/exec/waitpid/pipe |
| 信号处理 | server.c | sigaction (SIGINT/SIGTERM/SIGCHLD) |
| 内存管理 | 全局 | malloc/free/strdup |
| 时间处理 | logger.c/http.c | time/strftime/gmtime |
| 字符串处理 | http.c/config.c | strtok_r/sscanf/snprintf |

---

## 三、运行说明

### 3.1 环境要求

- **操作系统**：GNU/Linux（推荐 Ubuntu 20.04+ / CentOS 7+）
- **编译器**：GCC 5.0+（支持 C99 标准）
- **构建工具**：GNU Make
- **可选依赖**：curl（测试用）
- **库依赖**：pthread（POSIX线程库，系统自带）

### 3.2 编译

```bash
# 克隆或解压项目后进入目录
cd linux_exp

# 编译（release版本，-O2优化）
make

# 编译调试版本（带-g符号，无优化）
make debug

# 清理并重新编译
make rebuild

# 查看所有make选项
make help
```

### 3.3 运行

```bash
# 使用默认配置运行
./bin/lighthttp

# 使用自定义配置文件
./bin/lighthttp conf/server.conf

# 后台守护进程模式
./bin/lighthttp -d

# 查看帮助
./bin/lighthttp -h
```

### 3.4 测试

```bash
# 使用make自带测试
make test

# 运行完整测试套件
./scripts/test.sh

# 手动测试（用curl）
curl -v http://localhost:8080/
curl http://localhost:8080/test.html
curl http://localhost:8080/cgi-bin/test.cgi?name=Linux
curl http://localhost:8080/cgi-bin/info.cgi
```

### 3.5 配置文件

编辑 `conf/server.conf` 可自定义服务器行为：

```ini
host = 0.0.0.0           # 监听地址
port = 8080              # 监听端口
thread_count = 8         # 工作线程数
root_dir = ./www         # Web根目录
enable_dir_listing = 1   # 目录浏览开关
enable_cgi = 1           # CGI开关
```

---

## 四、实验结果

### 4.1 功能测试截图（预期结果）

#### 首页访问 (200 OK)
```
$ curl -I http://localhost:8080/
HTTP/1.1 200 OK
Server: LightHTTP/1.0
Content-Type: text/html; charset=utf-8
```

#### 静态文件服务
```
$ curl http://localhost:8080/sample.txt
===============================================
  LightHTTP Server - Sample Text File
===============================================
...
```

#### 目录浏览
```
$ curl http://localhost:8080/docs/
<!DOCTYPE html>
<html lang="zh-CN">
...
<h1>📂 Directory listing for /docs/</h1>
```

#### CGI动态页面
```
$ curl "http://localhost:8080/cgi-bin/test.cgi?name=Linux"
Content-Type: text/html; charset=utf-8
...
👋 你好，Linux！欢迎来到CGI动态页面。
```

#### 404错误处理
```
$ curl http://localhost:8080/nonexistent.html
HTTP/1.1 404 Not Found
...
<h1>404</h1>
```

### 4.2 并发性能

使用 Apache Bench 进行压力测试（预期结果）：

```bash
$ ab -n 10000 -c 100 http://localhost:8080/
# 预期结果：
# Requests per second: ~5000-10000 (取决于硬件)
# 所有请求返回200状态码
```

---

## 五、文件结构

```
linux_exp/
├── Makefile                  # 构建系统
├── README.md                 # 项目文档（本文件）
├── conf/
│   └── server.conf           # 服务器配置文件
├── src/
│   ├── main.c                # 主程序入口（参数解析/守护进程）
│   ├── server.h              # 服务器核心头文件
│   ├── server.c              # 服务器核心（监听/分发/文件服务/CGI）
│   ├── http.h                # HTTP协议头文件
│   ├── http.c                # HTTP协议（请求解析/响应构建/MIME）
│   ├── thread_pool.h         # 线程池头文件
│   ├── thread_pool.c         # 线程池（任务队列/线程管理）
│   ├── logger.h              # 日志系统头文件
│   ├── logger.c              # 日志系统（分级日志/文件输出）
│   ├── config.h              # 配置系统头文件
│   └── config.c              # 配置系统（解析/默认值）
├── www/
│   ├── index.html            # 首页
│   ├── test.html             # 测试页面
│   ├── style.css             # 示例CSS
│   ├── script.js             # 示例JavaScript
│   ├── sample.txt            # 示例文本文件
│   ├── docs/                 # 目录浏览演示
│   │   ├── readme.txt
│   │   └── api-guide.txt
│   └── cgi-bin/              # CGI程序目录（纯C实现）
│       ├── test.c             # C CGI源码 - 参数处理演示
│       ├── test.cgi           # C CGI编译产物
│       ├── info.c             # C CGI源码 - 系统信息展示
│       └── info.cgi           # C CGI编译产物
├── scripts/
│   └── test.sh               # 自动化测试脚本
└── logs/                     # 日志文件目录
```

---

## 六、开发工具使用说明

本项目全程在 Linux 环境下使用以下工具完成开发：

| 工具 | 用途 | 示例命令 |
|------|------|----------|
| **gcc** | C语言编译 | `gcc -Wall -O2 -c main.c -o main.o` |
| **make** | 构建管理 | `make`, `make clean`, `make debug` |
| **gdb** | 调试器 | `gdb ./bin/lighthttp` |
| **vim** | 代码编辑 | `vim src/server.c` |
| **curl** | HTTP测试 | `curl -v http://localhost:8080/` |
| **valgrind** | 内存检查 | `valgrind --leak-check=full ./bin/lighthttp` |
| **strace** | 系统调用追踪 | `strace -f ./bin/lighthttp` |

---

## 七、总结与展望

### 已实现功能
- 完整的 HTTP/1.1 服务器（GET/POST/HEAD）
- 多线程 + 线程池架构
- 静态文件服务（30+ MIME类型）
- 目录浏览（美观HTML页面）
- CGI 支持（纯C语言编译的二进制CGI程序）
- 配置文件 + 命令行参数
- 分级日志系统
- 安全防护（防目录遍历）
- Keep-Alive 长连接
- 优雅退出（信号处理）

### 可扩展方向
- 添加 HTTPS/TLS 支持（OpenSSL）
- 实现 FastCGI 协议
- 添加访问控制（IP黑白名单）
- 支持虚拟主机
- 添加反向代理功能
- 实现 URL Rewrite
- 添加缓存机制