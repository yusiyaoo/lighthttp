# ============================================
# LightHTTP - Makefile
# Linux Programming Course Project
# ============================================

# 编译器与标志
CC       = gcc
CFLAGS   = -Wall -Wextra -std=gnu99 -D_GNU_SOURCE -U_FORTIFY_SOURCE
OPTFLAGS = -O2
DBGFLAGS = -g -O0 -DDEBUG
LDFLAGS  = -lpthread

# 目录
SRCDIR   = src
OBJDIR   = obj
BINDIR   = bin
LOGDIR   = logs
CGIDIR   = www/cgi-bin

# 目标可执行文件
TARGET   = $(BINDIR)/lighthttp

# 源文件
SRCS = $(SRCDIR)/main.c \
       $(SRCDIR)/server.c \
       $(SRCDIR)/http.c \
       $(SRCDIR)/thread_pool.c \
       $(SRCDIR)/logger.c \
       $(SRCDIR)/config.c

# CGI程序源文件
CGI_SRCS = $(CGIDIR)/test.c \
           $(CGIDIR)/info.c

# CGI程序目标
CGI_TARGETS = $(CGIDIR)/test.cgi \
              $(CGIDIR)/info.cgi

# 目标文件
OBJS = $(SRCS:$(SRCDIR)/%.c=$(OBJDIR)/%.o)

# 头文件依赖
DEPS = $(SRCDIR)/server.h \
       $(SRCDIR)/http.h \
       $(SRCDIR)/thread_pool.h \
       $(SRCDIR)/logger.h \
       $(SRCDIR)/config.h

# ============================================
# 主要目标
# ============================================

.PHONY: all clean rebuild debug run help dirs cgi

all: dirs $(TARGET) cgi
	@echo ""
	@echo "  ✓ Build completed: $(TARGET)"
	@echo "  ✓ CGI programs built: $(CGI_TARGETS)"
	@echo "  Run with: ./$(TARGET)"
	@echo ""

# CGI程序编译
cgi: $(CGI_TARGETS)

$(CGIDIR)/test.cgi: $(CGIDIR)/test.c
	@echo "  CC    $< -> $@"
	@$(CC) $(CFLAGS) -O2 -o $@ $<
	@chmod +x $@

$(CGIDIR)/info.cgi: $(CGIDIR)/info.c
	@echo "  CC    $< -> $@"
	@$(CC) $(CFLAGS) -O2 -o $@ $<
	@chmod +x $@

# 创建必要的目录
dirs:
	@mkdir -p $(OBJDIR) $(BINDIR) $(LOGDIR)

# 链接目标
$(TARGET): $(OBJS)
	@echo "  LD    $@"
	@$(CC) $(CFLAGS) $(OPTFLAGS) -o $@ $^ $(LDFLAGS)

# 编译源文件为对象文件
$(OBJDIR)/%.o: $(SRCDIR)/%.c $(DEPS)
	@echo "  CC    $<"
	@$(CC) $(CFLAGS) $(OPTFLAGS) -c $< -o $@

# ============================================
# 调试构建
# ============================================

debug: CFLAGS += $(DBGFLAGS)
debug: OPTFLAGS =
debug: clean dirs $(TARGET)
	@echo ""
	@echo "  ✓ Debug build completed: $(TARGET)"
	@echo "  Debug with: gdb ./$(TARGET)"
	@echo ""

# ============================================
# 运行
# ============================================

run: all
	@echo "Starting LightHTTP server..."
	@./$(TARGET) conf/server.conf

rund: debug
	@echo "Starting LightHTTP server (debug mode)..."
	@gdb -q -ex run ./$(TARGET)

# ============================================
# 清理
# ============================================

clean:
	@echo "  Cleaning build artifacts..."
	@rm -rf $(OBJDIR) $(BINDIR)
	@echo "  ✓ Clean completed"

# 完全清理（包括日志）
distclean: clean
	@echo "  Cleaning logs..."
	@rm -rf $(LOGDIR)
	@echo "  ✓ Distclean completed"

# 重新构建
rebuild: clean all

# ============================================
# 安装
# ============================================

install: all
	@echo "  Installing LightHTTP..."
	@install -d /usr/local/bin
	@install -m 755 $(TARGET) /usr/local/bin/lighthttp
	@echo "  ✓ Installed to /usr/local/bin/lighthttp"

uninstall:
	@echo "  Uninstalling LightHTTP..."
	@rm -f /usr/local/bin/lighthttp
	@echo "  ✓ Uninstalled"

# ============================================
# 测试
# ============================================

test: all
	@echo "========================================="
	@echo "  LightHTTP - Quick Test"
	@echo "========================================="
	@echo ""
	@echo "1. Starting server in background..."
	@./$(TARGET) conf/server.conf &
	@sleep 1
	@echo ""
	@echo "2. Testing HTTP GET / ..."
	@curl -s -o /dev/null -w "   HTTP Status: %{http_code}\n" http://localhost:8080/ || echo "   Server not reachable"
	@echo ""
	@echo "3. Testing HTTP GET /test.html ..."
	@curl -s -o /dev/null -w "   HTTP Status: %{http_code}\n" http://localhost:8080/test.html || echo "   Server not reachable"
	@echo ""
	@echo "4. Testing 404 ..."
	@curl -s -o /dev/null -w "   HTTP Status: %{http_code}\n" http://localhost:8080/nonexistent || echo "   Server not reachable"
	@echo ""
	@echo "5. Stopping server..."
	@kill %1 2>/dev/null || true
	@echo "   ✓ Test completed"

# ============================================
# 帮助
# ============================================

help:
	@echo "============================================"
	@echo "  LightHTTP - Build System Help"
	@echo "============================================"
	@echo ""
	@echo "Targets:"
	@echo "  make           Build the server (release)"
	@echo "  make debug     Build with debug symbols"
	@echo "  make run       Build and run the server"
	@echo "  make rund      Build and debug with GDB"
	@echo "  make clean     Remove build artifacts"
	@echo "  make rebuild   Clean and rebuild"
	@echo "  make test      Build and run quick tests"
	@echo "  make install   Install to /usr/local/bin"
	@echo "  make uninstall Remove installation"
	@echo "  make help      Display this help"
	@echo ""
	@echo "Variables:"
	@echo "  CC=$(CC)"
	@echo "  CFLAGS=$(CFLAGS)"
	@echo "  OPTFLAGS=$(OPTFLAGS)"
	@echo ""
