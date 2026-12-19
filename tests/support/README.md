# 本地 HTTP 测试服务器

`TestHttpServer` 是仅供测试使用的进程内 HTTP/1.1 服务器：

- 只监听 `127.0.0.1`；
- 默认使用端口 `0`，由系统分配空闲端口；
- 不依赖 Python、Node、公网或 DNS；
- 支持动态路由、请求记录和 `RequestGate`，用于稳定模拟慢响应、超时和取消；
- 支持 HTTP 和 HTTPS；TLS 证书在启动时动态生成；
- 证书包含 `DNS:localhost` 和 `IP:127.0.0.1` SAN；
- 支持 Windows、macOS 和 Linux 的原生 socket + OpenSSL。

## 手动运行

构建后可启动独立工具：

```bash
./build-debug/tests/http_test_server                  # HTTP，自动选择端口
./build-debug/tests/http_test_server 18080            # HTTP，指定端口
./build-debug/tests/http_test_server --https 18443   # HTTPS
```

HTTPS 模式会在当前目录写出 `http_test_server_ca.pem`，可通过
`SimpleHttpClient::SetCaBundleFile()` 或 `curl --cacert` 信任该测试 CA。

按 Enter 停止。默认路由：

| 路径 | 行为 |
|---|---|
| `/ok` | `200`，body `hello-world` |
| `/echo-header` | 返回 `X-Custom-Header` 的值 |
| `/post` | 回显 POST body 和 `X-Custom-Header` |
| `/slow` | 延迟 400ms 后响应 |
| `/redirect` | 302 跳转到 `/ok` |
| `/status` | 404，body `missing` |
| `/close` | 不返回响应，直接关闭连接 |

## 在测试中使用

```cpp
#include "test_http_server.h"

test_support::TestHttpServer server;
test_support::InstallDefaultRoutes(server);
CHECK(server.Start());

auto response = SimpleHttpClient::GetDetailed(server.url("/ok"));
```

启动 HTTPS 并信任本次生成的测试 CA：

```cpp
test_support::TestHttpServer tls_server;
test_support::InstallDefaultRoutes(tls_server);
CHECK(tls_server.StartHttps());

// 将 tls_server.certificate_pem() 写入临时 PEM 文件。
simple_http_client::SimpleHttpClient::SetCaBundleFile(ca_path);
auto response = SimpleHttpClient::GetDetailed(tls_server.url("/ok"));
```

测试结束后调用 `SetCaBundleFile("")` 恢复系统默认 CA。若另一个 HTTPS
服务器使用不同的自签名证书，客户端应返回证书校验错误，可用于反向验证
peer verification 没有被关闭。

注册自定义路由并检查请求：

```cpp
server.On("/echo", [](const test_support::HttpRequest& request) {
    return test_support::HttpResponse::Ok(request.body);
});

// ... 发起请求 ...

for (const auto& request : server.requests()) {
    CHECK(request.method == "POST");
    CHECK(request.Header("Content-Type") == "application/x-www-form-urlencoded");
}
```

使用门闩等待请求进入，避免固定 `sleep`：

```cpp
auto gate = server.CreateGate();
server.On("/hold", [gate](const test_support::HttpRequest&) {
    gate->Enter();  // 等待测试调用 Release()
    return test_support::HttpResponse::Ok("released");
});

// 发起异步请求...
CHECK(gate->WaitUntilEntered());
// 此时可以确定性地测试 RemoveSession、超时或 Shutdown。
gate->Release();
```

`TestHttpServer::Stop()` 会释放所有由它创建的 gate，并 join accept/connection 线程，避免测试结束后仍有服务器线程访问已销毁的路由。
