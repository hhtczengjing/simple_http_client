# 高级使用指南

## 异步请求

Simple HTTP Client 使用专用 libuv HTTP 事件线程处理异步请求，并在独立回调线程执行用户回调。回调不运行在 curl I/O 线程，也不保证运行在提交请求的线程。

### 简单异步 GET 请求

```cpp
#include <simple_http_client/simple_http_client.h>
#include <iostream>

using namespace simple_http_client;

void OnResponseReceived(const HttpResponse& response) {
    if (response.IsSuccessful()) {
        std::cout << "异步响应: " << response.GetBody() << std::endl;
    } else {
        std::cerr << "异步请求失败: " << response.GetError() << std::endl;
    }
}

int main() {
    // 发起异步请求
    SimpleHttpClient::GetAsync("https://api.example.com/data", OnResponseReceived);

    // 可以在请求处理期间做其他工作
    std::cout << "请求进行中..." << std::endl;

    // 等待请求完成（简化版，详见下文更好的模式）
    std::this_thread::sleep_for(std::chrono::seconds(5));

    return 0;
}
```

### 异步 POST（带参数）

```cpp
std::map<std::string, std::string> params = {
    {"name", "张三"},
    {"email", "zhangsan@example.com"}
};

SimpleHttpClient::PostAsync(
    "https://api.example.com/submit",
    params,
    [](const HttpResponse& response) {
        std::cout << "状态码: " << response.GetStatusCode() << std::endl;
    }
);
```

### 异步请求（自定义请求头）

```cpp
std::map<std::string, std::string> headers = {
    {"Authorization", "Bearer token123"}
};

SimpleHttpClient::GetAsyncWithHeaders(
    "https://api.example.com/data",
    headers,
    [](const HttpResponse& response) {
        if (response.IsSuccessful()) {
            std::cout << response.GetBody() << std::endl;
        }
    }
);
```

### 并发异步请求

```cpp
#include <atomic>
#include <iostream>

int main() {
    std::atomic<int> completed = 0;
    int total_requests = 5;

    for (int i = 1; i <= total_requests; ++i) {
        std::string url = "https://api.example.com/user/" + std::to_string(i);

        SimpleHttpClient::GetAsync(url, [&completed](const HttpResponse& response) {
            std::cout << "用户 " << response.GetBody() << " 加载完成" << std::endl;
            completed++;
        });
    }

    // 等待所有请求完成
    while (completed < total_requests) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    return 0;
}
```

### 详细异步响应

```cpp
SimpleHttpClient::GetAsyncDetailed(
    "https://api.example.com/data",
    [](const HttpResponse& response) {
        std::cout << "状态码: " << response.GetStatusCode() << std::endl;
        std::cout << "响应体: " << response.GetBody() << std::endl;

        // 访问响应头
        for (const auto& [key, value] : response.GetHeaders()) {
            std::cout << key << ": " << value << std::endl;
        }
    }
);
```

## 性能考虑

### 同步 vs 异步

- **同步**：阻塞，直到收到响应
  - 用途：简单脚本、单个请求
  - 优点：错误处理更简单

- **异步**：非阻塞，使用线程池
  - 用途：多个并发请求
  - 优点：资源利用更好

### 连接复用

库会自动维护连接池以提高性能：

```cpp
// 这些请求会在可能的情况下复用连接
SimpleHttpClient::Get("https://api.example.com/data1");
SimpleHttpClient::Get("https://api.example.com/data2");
SimpleHttpClient::Get("https://api.example.com/data3");
```

### 超时管理

```cpp
// 根据网络情况设置合适的超时
SimpleHttpClient::SetTimeout(30000);  // 30 秒（慢速网络）
// 或者
SimpleHttpClient::SetTimeout(5000);   // 5 秒（快速网络）
```

## 高级错误处理

### 详细错误信息

```cpp
auto response = SimpleHttpClient::Get("https://api.example.com/data");

if (!response.IsSuccessful()) {
    int status = response.GetStatusCode();

    if (status == 0) {
        // 网络错误
        std::cerr << "网络错误: " << response.GetError() << std::endl;
    } else if (status >= 400 && status < 500) {
        // 客户端错误
        std::cerr << "客户端错误 " << status << std::endl;
    } else if (status >= 500) {
        // 服务器错误
        std::cerr << "服务器错误 " << status << std::endl;
    }
}
```

### 指数退避重试

```cpp
#include <thread>
#include <chrono>

HttpResponse MakeRequestWithBackoff(
    const std::string& url,
    int max_retries = 3,
    int initial_delay_ms = 100
) {
    int delay_ms = initial_delay_ms;

    for (int attempt = 0; attempt < max_retries; ++attempt) {
        auto response = SimpleHttpClient::Get(url);

        if (response.IsSuccessful()) {
            return response;
        }

        // 不重试 4xx 错误（除了 429）
        int status = response.GetStatusCode();
        if (status >= 400 && status < 500 && status != 429) {
            return response;
        }

        if (attempt < max_retries - 1) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
            delay_ms *= 2;  // 指数退避
        }
    }

    return SimpleHttpClient::Get(url);
}
```

## 线程安全

库在以下操作上是线程安全的：
- 从多个线程进行并发请求
- 设置日志（SetLogger）
- 配置超时（SetTimeout）
- 异步回调

示例：

```cpp
#include <thread>
#include <vector>

int main() {
    std::vector<std::thread> threads;

    for (int i = 0; i < 10; ++i) {
        threads.emplace_back([i]() {
            std::string url = "https://api.example.com/task/" + std::to_string(i);
            auto response = SimpleHttpClient::Get(url);
            std::cout << "线程 " << i << ": " << response.GetStatusCode() << std::endl;
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    return 0;
}
```

## 平台特定说明

### Windows

- 支持 HTTPS 通过 OpenSSL
- 所有操作完全兼容

### macOS

- 自动使用系统 OpenSSL
- CMake 处理框架链接

### Linux

- 需要 OpenSSL 开发库
- 需要 zlib 开发库

## 下一步

- [自定义日志](CUSTOM_LOGGING.md) - 为你的应用设置日志
- [基础使用](BASIC_USAGE.md) - 回顾基本操作
