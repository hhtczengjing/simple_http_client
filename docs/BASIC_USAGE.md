# 基础使用指南

## 概述

Simple HTTP Client 是一个轻量级的 C++ HTTP 客户端库，基于 libcurl 和 libuv。本指南涵盖最常见的使用场景。

## 构建和安装

### 前置要求

- CMake >= 3.16
- C++11 兼容编译器（构建测试时需要 C++17）
- OpenSSL（用于 HTTPS 支持）
- zlib（用于压缩）

### 构建

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### 安装

```bash
cmake --install build
```

## 快速开始

### 简单 GET 请求

```cpp
#include <simple_http_client/simple_http_client.h>
#include <iostream>

using namespace simple_http_client;

int main() {
    auto response = SimpleHttpClient::Get("https://api.example.com/data");

    if (response.IsSuccessful()) {
        std::cout << "状态码: " << response.GetStatusCode() << std::endl;
        std::cout << "响应体: " << response.GetBody() << std::endl;
    } else {
        std::cerr << "错误: " << response.GetError() << std::endl;
    }

    return 0;
}
```

### POST 请求（带参数）

```cpp
std::map<std::string, std::string> params = {
    {"key", "value"},
    {"name", "张三"}
};

auto response = SimpleHttpClient::Post("https://api.example.com/submit", params);
```

### GET 请求（自定义请求头）

```cpp
std::map<std::string, std::string> headers = {
    {"Authorization", "Bearer token123"},
    {"User-Agent", "MyApp/1.0"}
};

auto response = SimpleHttpClient::GetWithHeaders("https://api.example.com/data", headers);
```

### POST 请求（自定义请求头）

```cpp
std::map<std::string, std::string> headers = {
    {"Authorization", "Bearer token123"}
};
std::map<std::string, std::string> params = {
    {"data", "value"}
};

auto response = SimpleHttpClient::PostWithHeaders(
    "https://api.example.com/submit",
    headers,
    params
);
```

### 下载文件

```cpp
auto response = SimpleHttpClient::Download(
    "https://example.com/file.zip",
    "/local/path/file.zip"
);

if (response.IsSuccessful()) {
    std::cout << "文件下载成功" << std::endl;
}
```

## 响应处理

### 检查响应状态

```cpp
auto response = SimpleHttpClient::Get("https://api.example.com/data");

// 检查是否成功
if (response.IsSuccessful()) {
    // 状态码 200-299
}

// 获取状态码
int status = response.GetStatusCode();

// 获取错误信息
std::string error = response.GetError();
```

### 获取响应详情

```cpp
// 使用 GetDetailed 获取完整响应信息
auto response = SimpleHttpClient::GetDetailed("https://api.example.com/data");

std::cout << "状态码: " << response.GetStatusCode() << std::endl;
std::cout << "响应体: " << response.GetBody() << std::endl;

// 访问响应头
for (const auto& [key, value] : response.GetHeaders()) {
    std::cout << key << ": " << value << std::endl;
}
```

## 配置

### 设置请求超时

```cpp
// 设置超时为 10 秒（单位：毫秒）
SimpleHttpClient::SetTimeout(10000);

// 之后所有请求都会使用这个超时
auto response = SimpleHttpClient::Get("https://api.example.com/data");
```

### 获取当前超时

```cpp
int timeout_ms = SimpleHttpClient::GetTimeout();
std::cout << "当前超时: " << timeout_ms << "ms" << std::endl;
```

## 常见模式

### 错误处理

```cpp
auto response = SimpleHttpClient::Get("https://api.example.com/data");

if (!response.IsSuccessful()) {
    std::cerr << "请求失败: " << response.GetError() << std::endl;
    std::cerr << "HTTP 状态码: " << response.GetStatusCode() << std::endl;
    return 1;
}

std::cout << "响应: " << response.GetBody() << std::endl;
return 0;
```

### 多个请求

```cpp
std::vector<std::string> urls = {
    "https://api.example.com/user/1",
    "https://api.example.com/user/2",
    "https://api.example.com/user/3"
};

for (const auto& url : urls) {
    auto response = SimpleHttpClient::Get(url);
    if (response.IsSuccessful()) {
        std::cout << response.GetBody() << std::endl;
    }
}
```

### 重试逻辑

```cpp
auto MakeRequestWithRetry(const std::string& url, int max_retries = 3) {
    for (int i = 0; i < max_retries; ++i) {
        auto response = SimpleHttpClient::Get(url);
        if (response.IsSuccessful()) {
            return response;
        }
        std::cerr << "重试 " << i + 1 << " 失败" << std::endl;
    }
    // 返回最后一次失败的响应
    return SimpleHttpClient::Get(url);
}
```

## 编译

### CMake 集成

在你的 `CMakeLists.txt` 中添加：

```cmake
find_package(simplehttpclient 1.0 CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE simplehttpclient::simplehttpclient)
```

然后通过 `CMAKE_PREFIX_PATH` 指定安装前缀。源码子目录集成、OpenSSL/zlib 准备和 Windows/vcpkg 配置见 [外部项目集成指南](INTEGRATION.md)。

### 手动编译

手工编译不能只添加 `-lsimplehttpclient -lcurl -luv`，还需要处理 OpenSSL、zlib、线程库及平台系统库，并注意静态链接顺序。非 CMake 项目的头文件和运行时要求同样见 [外部项目集成指南](INTEGRATION.md)。

## API 参考

完整的 API 文档请参考 [API_REFERENCE.md](API_REFERENCE.md)。

## 下一步

- [高级使用](ADVANCED_USAGE.md) - 学习异步请求和自定义日志
- [自定义日志](CUSTOM_LOGGING.md) - 与你的日志框架集成
- [外部项目集成](INTEGRATION.md) - 安装包、源码集成和依赖管理
