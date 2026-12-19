# Simple HTTP Client

[![CI](https://github.com/hhtczengjing/simple_http_client/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/hhtczengjing/simple_http_client/actions/workflows/ci.yml)

一个轻量级、跨平台的 C++ HTTP 客户端库，基于 libcurl 和 libuv。

## 核心特性

- 🚀 **高性能**：专用 libuv HTTP 事件线程，异步回调在独立回调线程执行
- 🔄 **双 API**：同步（阻塞）和异步（非阻塞）接口都支持
- 🛡️ **安全异步**：完整的生命周期管理，无线程爆炸问题
- 📦 **跨平台**：支持 Linux、macOS 和 Windows
- ⚙️ **灵活配置**：自定义请求头、参数、超时和日志
- 🔍 **详细响应**：完整的 HTTP 响应信息（响应头、状态码、响应体）
- 📝 **Header-Only 日志**：可插拔日志接口，无外部依赖

## 快速开始

### 构建

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build
```

### 简单 GET 请求

```cpp
#include <simple_http_client/simple_http_client.h>
#include <iostream>

using namespace simple_http_client;

int main() {
    auto response = SimpleHttpClient::GetDetailed("https://api.example.com/data");

    if (response.IsSuccessful()) {
        std::cout << response.GetBody() << std::endl;
    } else {
        std::cerr << "错误: " << response.GetError() << std::endl;
    }

    return 0;
}
```

### POST 请求

```cpp
std::map<std::string, std::string> params = {
    {"name", "张三"},
    {"email", "zhangsan@example.com"}
};

auto response = SimpleHttpClient::Post("https://api.example.com/submit", params);
```

## 文档

- **[基础使用](docs/BASIC_USAGE.md)** - 常见用法和模式
- **[高级使用](docs/ADVANCED_USAGE.md)** - 异步请求和性能优化
- **[API 参考](docs/API_REFERENCE.md)** - 完整的 API 文档
- **[自定义日志](docs/CUSTOM_LOGGING.md)** - 与你的日志框架集成

## 关键 API

### 同步方法

```cpp
// 简单 GET
HttpResponse response = SimpleHttpClient::Get(url);

// GET 请求（自定义请求头）
HttpResponse response = SimpleHttpClient::GetWithHeaders(url, headers);

// 简单 POST
HttpResponse response = SimpleHttpClient::Post(url, params);

// POST 请求（自定义请求头）
HttpResponse response = SimpleHttpClient::PostWithHeaders(url, headers, params);

// 下载文件（成功返回 true）
bool downloaded = SimpleHttpClient::Download(url, save_path);
```

### 异步方法

```cpp
// 异步 GET
SimpleHttpClient::GetAsync(url, [](const HttpResponse& resp) {
    // 回调运行在内部回调线程，而非提交请求的线程或 curl I/O 线程
    std::cout << resp.GetBody() << std::endl;
});

// 异步 POST
SimpleHttpClient::PostAsync(url, params, [](const HttpResponse& resp) {
    // 处理响应
});
```

### 配置

```cpp
// 设置超时（单位：毫秒）
SimpleHttpClient::SetTimeout(30000);  // 30 秒

// 获取当前超时
int timeout_ms = SimpleHttpClient::GetTimeout();

// 可选：使用自定义 PEM CA（私有 CA / 测试环境）；传空字符串恢复默认
SimpleHttpClient::SetCaBundleFile("/path/to/ca.pem");
```

## 响应处理

```cpp
auto response = SimpleHttpClient::Get(url);

// 检查是否成功
if (response.IsSuccessful()) {
    // 状态码 200-299
}

// 获取状态码
int status = response.GetStatusCode();

// 获取响应体
std::string body = response.GetBody();

// 获取错误信息
std::string error = response.GetError();

// 获取响应头
auto headers = response.GetHeaders();
```

## 日志

默认情况下，库不执行任何日志记录。要添加日志支持：

```cpp
#include <simple_http_client/logger.h>

class MyLogger : public simple_http_client::Logger {
    // 实现日志接口
};

auto logger = std::make_shared<MyLogger>();
simple_http_client::SetLogger(logger);
```

查看 [自定义日志](docs/CUSTOM_LOGGING.md) 了解 spdlog、glog 和其他框架的集成示例。

## 运行测试

测试使用 GoogleTest/GoogleMock 和 CTest。若系统未安装 GTest，CMake 会自动下载固定版本的 GoogleTest。

```bash
cmake -S . -B build -DSIMPLEHTTPCLIENT_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build -C Release --output-on-failure -LE external
```

测试标签：

- `unit`：GoogleTest 单元测试
- `integration`：本地 loopback HTTP/HTTPS 集成测试
- `smoke`：基础冒烟测试
- `external`：依赖公共互联网服务的示例测试，默认 CI 不运行

如需生成覆盖率报告，可在配置时添加 `-DSIMPLEHTTPCLIENT_ENABLE_COVERAGE=ON`（需要 GCC/Clang 和 `gcovr`）。

## 系统要求

- CMake >= 3.16
- C++17 编译器
- OpenSSL（用于 HTTPS）
- zlib（用于压缩）

## 支持的平台

- Linux（gcc、clang）
- macOS（clang）
- Windows（MSVC）

## 许可证

MIT 许可证

## 致谢

核心代码派生自 [NIM_PC_Demo](https://github.com/netease-kit/NIM_PC_Demo)
