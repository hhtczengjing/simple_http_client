# 自定义日志指南

## 概述

Simple HTTP Client 提供了一个**纯可插拔的日志接口**，没有任何内置日志实现。你可以选择性地注入自己的日志框架。

## 默认行为（无日志）

默认情况下，库不执行任何日志记录：

```cpp
#include <simple_http_client/simple_http_client.h>

using namespace simple_http_client;

int main() {
    // 无日志输出
    auto response = SimpleHttpClient::Get("https://api.example.com/data");
    return 0;
}
```

## 日志接口

所有自定义日志器必须实现此接口：

```cpp
namespace simple_http_client {

enum class LogLevel {
  TRACE = 0,
  DEBUG = 1,
  INFO = 2,
  WARN = 3,
  ERR = 4,
  CRITICAL = 5,
  OFF = 6
};

class Logger {
 public:
  virtual ~Logger() = default;

  virtual void SetLevel(LogLevel level) = 0;
  virtual LogLevel GetLevel() const = 0;

  virtual void Trace(const std::string& message) = 0;
  virtual void Debug(const std::string& message) = 0;
  virtual void Info(const std::string& message) = 0;
  virtual void Warn(const std::string& message) = 0;
  virtual void Error(const std::string& message) = 0;
  virtual void Critical(const std::string& message) = 0;

  virtual void DebugF(const char* fmt, ...) = 0;
  virtual void InfoF(const char* fmt, ...) = 0;
  virtual void WarnF(const char* fmt, ...) = 0;
  virtual void ErrorF(const char* fmt, ...) = 0;
};

}
```

## 简单控制台日志器

这是一个最小的控制台输出实现：

```cpp
#include <simple_http_client/logger.h>
#include <iostream>
#include <cstdarg>

class ConsoleLogger : public simple_http_client::Logger {
 public:
  void SetLevel(simple_http_client::LogLevel level) override {
    current_level = level;
  }

  simple_http_client::LogLevel GetLevel() const override {
    return current_level;
  }

  void Debug(const std::string& message) override {
    std::cout << "[调试] " << message << std::endl;
  }

  void Info(const std::string& message) override {
    std::cout << "[信息] " << message << std::endl;
  }

  void Warn(const std::string& message) override {
    std::cout << "[警告] " << message << std::endl;
  }

  void Error(const std::string& message) override {
    std::cerr << "[错误] " << message << std::endl;
  }

  void Critical(const std::string& message) override {
    std::cerr << "[严重] " << message << std::endl;
  }

  void Trace(const std::string& message) override {
    std::cout << "[跟踪] " << message << std::endl;
  }

  void DebugF(const char* fmt, ...) override {
    va_list args;
    va_start(args, fmt);
    printf("[调试] ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
  }

  void InfoF(const char* fmt, ...) override {
    va_list args;
    va_start(args, fmt);
    printf("[信息] ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
  }

  void WarnF(const char* fmt, ...) override {
    va_list args;
    va_start(args, fmt);
    printf("[警告] ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
  }

  void ErrorF(const char* fmt, ...) override {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, "[错误] ");
    vfprintf(stderr, fmt, args);
    fprintf(stderr, "\n");
    va_end(args);
  }

 private:
  simple_http_client::LogLevel current_level = simple_http_client::LogLevel::INFO;
};

// 使用示例
int main() {
    auto logger = std::make_shared<ConsoleLogger>();
    simple_http_client::SetLogger(logger);

    auto response = simple_http_client::SimpleHttpClient::Get("https://api.example.com/data");
    return 0;
}
```

## 与 spdlog 集成

如果你想使用 [spdlog](https://github.com/gabime/spdlog)：

```cpp
#include <simple_http_client/logger.h>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

class SpdlogAdapter : public simple_http_client::Logger {
 public:
  explicit SpdlogAdapter(std::shared_ptr<spdlog::logger> spdlog_logger)
      : logger(spdlog_logger) {}

  void SetLevel(simple_http_client::LogLevel level) override {
    // 转换并设置日志级别
  }

  simple_http_client::LogLevel GetLevel() const override {
    return simple_http_client::LogLevel::INFO;
  }

  void Debug(const std::string& message) override {
    logger->debug(message);
  }

  void Info(const std::string& message) override {
    logger->info(message);
  }

  void Warn(const std::string& message) override {
    logger->warn(message);
  }

  void Error(const std::string& message) override {
    logger->error(message);
  }

  void Critical(const std::string& message) override {
    logger->critical(message);
  }

  void Trace(const std::string& message) override {
    logger->trace(message);
  }

  void DebugF(const char* fmt, ...) override {
    char buffer[4096];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    logger->debug(buffer);
  }

  void InfoF(const char* fmt, ...) override {
    // 实现格式化日志
  }

  void WarnF(const char* fmt, ...) override {
    // 实现格式化日志
  }

  void ErrorF(const char* fmt, ...) override {
    // 实现格式化日志
  }

 private:
  std::shared_ptr<spdlog::logger> logger;
};

// 使用示例
int main() {
    auto spdlog_logger = spdlog::stdout_color_mt("http_client");
    auto adapter = std::make_shared<SpdlogAdapter>(spdlog_logger);
    simple_http_client::SetLogger(adapter);

    auto response = simple_http_client::SimpleHttpClient::Get("https://api.example.com/data");
    return 0;
}
```

## 与 Google glog 集成

如果你想使用 [Google glog](https://github.com/google/glog)：

```cpp
#include <simple_http_client/logger.h>
#include <glog/logging.h>

class GlogAdapter : public simple_http_client::Logger {
 public:
  void SetLevel(simple_http_client::LogLevel level) override {
    // glog 不支持按模块设置日志级别
  }

  simple_http_client::LogLevel GetLevel() const override {
    return simple_http_client::LogLevel::INFO;
  }

  void Debug(const std::string& message) override {
    DLOG(INFO) << message;
  }

  void Info(const std::string& message) override {
    LOG(INFO) << message;
  }

  void Warn(const std::string& message) override {
    LOG(WARNING) << message;
  }

  void Error(const std::string& message) override {
    LOG(ERROR) << message;
  }

  void Critical(const std::string& message) override {
    LOG(FATAL) << message;
  }

  void Trace(const std::string& message) override {
    DLOG(INFO) << message;
  }

  void DebugF(const char* fmt, ...) override {
    // 实现格式化日志
  }

  void InfoF(const char* fmt, ...) override {
    // 实现格式化日志
  }

  void WarnF(const char* fmt, ...) override {
    // 实现格式化日志
  }

  void ErrorF(const char* fmt, ...) override {
    // 实现格式化日志
  }
};

// 使用示例
int main(int argc, char* argv[]) {
    google::InitGoogleLogging(argv[0]);
    auto adapter = std::make_shared<GlogAdapter>();
    simple_http_client::SetLogger(adapter);

    auto response = simple_http_client::SimpleHttpClient::Get("https://api.example.com/data");
    return 0;
}
```

## 访问日志器

如果你需要从自己的代码中记录日志：

```cpp
#include <simple_http_client/logger.h>

auto& logger = simple_http_client::GetLogger();
logger.Info("应用启动");
logger.DebugF("处理 URL: %s", url.c_str());
logger.Warn("检测到缓慢响应");
```

## 最佳实践

1. **提前初始化**：在发起任何请求前设置日志器
2. **线程安全**：确保你的 Logger 实现是线程安全的
3. **避免递归**：不要在日志回调中调用 HTTP 函数
4. **保持回调快速**：日志不应阻塞请求处理
5. **选择合适的级别**：开发用 DEBUG，生产用 INFO

## 性能影响

- **无日志（默认）**：零开销
- **自定义日志**：取决于实现
  - 简单控制台日志：最小开销
  - 文件日志：I/O 相关
  - 网络日志：网络相关

## 禁用日志

即使已设置日志器，你也可以禁用所有日志记录：

```cpp
auto disabled_logger = std::make_shared<DisabledLogger>();
simple_http_client::SetLogger(disabled_logger);
```

其中 `DisabledLogger` 是一个所有方法都为空的日志器。

## 下一步

- [基础使用](BASIC_USAGE.md) - 回到基本操作
- [高级使用](ADVANCED_USAGE.md) - 学习异步请求
