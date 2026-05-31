# API 参考

## 核心类

### SimpleHttpClient

主要的 HTTP 请求类。

#### 同步方法（阻塞）

```cpp
// 简单 GET 请求
static HttpResponse Get(const std::string& url);

// GET 请求（自定义请求头）
static HttpResponse GetWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers
);

// GET 请求（详细响应）
static HttpResponse GetDetailed(const std::string& url);

// 简单 POST 请求
static HttpResponse Post(
    const std::string& url,
    const std::map<std::string, std::string>& params
);

// POST 请求（自定义请求头）
static HttpResponse PostWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params
);

// POST 请求（详细响应）
static HttpResponse PostDetailed(
    const std::string& url,
    const std::map<std::string, std::string>& params
);

// POST 请求（自定义请求头和详细响应）
static HttpResponse PostDetailedWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params
);

// 下载文件到磁盘
static HttpResponse Download(
    const std::string& url,
    const std::string& save_path
);
```

#### 异步方法（非阻塞）

```cpp
// 异步 GET 请求
static void GetAsync(
    const std::string& url,
    std::function<void(const HttpResponse&)> callback
);

// 异步 GET 请求（自定义请求头）
static void GetAsyncWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    std::function<void(const HttpResponse&)> callback
);

// 异步 GET 请求（详细响应）
static void GetAsyncDetailed(
    const std::string& url,
    std::function<void(const HttpResponse&)> callback
);

// 异步 POST 请求
static void PostAsync(
    const std::string& url,
    const std::map<std::string, std::string>& params,
    std::function<void(const HttpResponse&)> callback
);

// 异步 POST 请求（自定义请求头）
static void PostAsyncWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params,
    std::function<void(const HttpResponse&)> callback
);

// 异步 POST 请求（详细响应）
static void PostAsyncDetailed(
    const std::string& url,
    const std::map<std::string, std::string>& params,
    std::function<void(const HttpResponse&)> callback
);

// 异步 POST 请求（自定义请求头和详细响应）
static void PostAsyncDetailedWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params,
    std::function<void(const HttpResponse&)> callback
);
```

#### 配置方法

```cpp
// 为所有请求设置超时（单位：毫秒）
static void SetTimeout(int timeout_ms);

// 获取当前超时
static int GetTimeout();
```

### HttpResponse

代表 HTTP 响应。

```cpp
// 获取 HTTP 状态码（0 表示网络错误）
int GetStatusCode() const;

// 获取响应体字符串
std::string GetBody() const;

// 获取错误信息（成功则为空）
std::string GetError() const;

// 检查响应是否成功（状态码 200-299）
bool IsSuccessful() const;

// 获取响应头
std::map<std::string, std::string> GetHeaders() const;
```

## 日志

### LogLevel 枚举

```cpp
enum class LogLevel {
  TRACE = 0,      // 最详细
  DEBUG = 1,
  INFO = 2,       // 默认级别
  WARN = 3,
  ERR = 4,
  CRITICAL = 5,   // 最严重
  OFF = 6         // 禁用日志
};
```

### Logger 接口

```cpp
class Logger {
 public:
  virtual ~Logger() = default;

  // 设置最小日志输出级别
  virtual void SetLevel(LogLevel level) = 0;

  // 获取当前日志级别
  virtual LogLevel GetLevel() const = 0;

  // 基础日志方法
  virtual void Trace(const std::string& message) = 0;
  virtual void Debug(const std::string& message) = 0;
  virtual void Info(const std::string& message) = 0;
  virtual void Warn(const std::string& message) = 0;
  virtual void Error(const std::string& message) = 0;
  virtual void Critical(const std::string& message) = 0;

  // 格式化日志方法（printf 风格）
  virtual void DebugF(const char* fmt, ...) = 0;
  virtual void InfoF(const char* fmt, ...) = 0;
  virtual void WarnF(const char* fmt, ...) = 0;
  virtual void ErrorF(const char* fmt, ...) = 0;
};
```

### 日志器管理

```cpp
// 获取当前日志器的引用
Logger& GetLogger();

// 设置自定义日志器实现
void SetLogger(std::shared_ptr<Logger> logger);

// 创建默认日志器（返回 nullptr - 无日志）
std::shared_ptr<Logger> CreateDefaultLogger(const std::string& name = "");
```

## HTTP 状态码

### 成功 (2xx)
- 200 OK
- 201 Created
- 204 No Content

### 重定向 (3xx)
- 300 Multiple Choices
- 301 Moved Permanently
- 302 Found
- 304 Not Modified

### 客户端错误 (4xx)
- 400 Bad Request
- 401 Unauthorized
- 403 Forbidden
- 404 Not Found
- 429 Too Many Requests

### 服务器错误 (5xx)
- 500 Internal Server Error
- 502 Bad Gateway
- 503 Service Unavailable
- 504 Gateway Timeout

## 线程安全

以下操作是线程安全的：
- 所有 `Get*` 和 `Post*` 方法（可从多线程调用）
- `SetTimeout()` 和 `GetTimeout()`
- `SetLogger()`
- 异步回调

## 常见请求头

在使用自定义请求头时，常见的请求头包括：

```cpp
std::map<std::string, std::string> headers = {
    // 认证
    {"Authorization", "Bearer token"},
    {"Authorization", "Basic username:password"},

    // 内容
    {"Content-Type", "application/json"},
    {"Content-Type", "application/x-www-form-urlencoded"},
    {"Accept", "application/json"},

    // 缓存
    {"Cache-Control", "no-cache"},
    {"ETag", "value"},

    // CORS
    {"Origin", "https://example.com"},

    // 其他
    {"User-Agent", "MyApp/1.0"},
    {"Accept-Encoding", "gzip, deflate"},
    {"Accept-Language", "zh-CN,zh;q=0.9"}
};
```

## 错误处理

当请求失败时，`response.GetStatusCode()` 返回：
- HTTP 状态码（1xx-5xx）代表 HTTP 错误
- 0 代表网络级别的错误

检查 `response.GetError()` 获取错误详情：
- 请求超时
- 连接被拒绝
- DNS 解析失败
- SSL 证书错误
- 等等

## 常见模式

### 检查成功

```cpp
auto response = SimpleHttpClient::Get(url);
if (response.IsSuccessful()) {
    // 状态码 200-299
    std::string body = response.GetBody();
}
```

### 处理不同的错误类型

```cpp
auto response = SimpleHttpClient::Get(url);
int status = response.GetStatusCode();

if (status == 0) {
    std::cerr << "网络错误: " << response.GetError() << std::endl;
} else if (status >= 400 && status < 500) {
    std::cerr << "客户端错误 " << status << std::endl;
} else if (status >= 500) {
    std::cerr << "服务器错误 " << status << std::endl;
}
```

## 另见

- [基础使用](BASIC_USAGE.md)
- [高级使用](ADVANCED_USAGE.md)
- [自定义日志](CUSTOM_LOGGING.md)
