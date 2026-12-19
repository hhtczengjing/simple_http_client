#ifndef SIMPLE_HTTP_CLIENT_TEST_SUPPORT_TEST_HTTP_SERVER_H_
#define SIMPLE_HTTP_CLIENT_TEST_SUPPORT_TEST_HTTP_SERVER_H_

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <future>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace test_support {

struct HttpRequest {
    std::string method;
    std::string target;
    std::string path;
    std::string query;
    std::string body;
    std::map<std::string, std::string> headers; // header names are lower-case

    std::string Header(const std::string& name) const;
};

struct HttpResponse {
    int status = 200;
    std::string reason;
    std::map<std::string, std::string> headers;
    std::string body;
    bool close_without_response = false;

    static HttpResponse Ok(std::string body = "");
    static HttpResponse Status(int status, std::string body);
    static HttpResponse Redirect(std::string location, int status = 302);
    static HttpResponse CloseWithoutResponse();
};

using HttpRequestHandler =
    std::function<HttpResponse(const HttpRequest& request)>;

// Allows a test to wait until a request reaches a handler and then release it
// deterministically instead of sleeping.
class RequestGate {
public:
    RequestGate();

    bool WaitUntilEntered(std::chrono::milliseconds timeout =
                              std::chrono::seconds(5));
    void Enter();
    void Release();
    bool released() const;

private:
    std::promise<void> entered_promise_;
    std::shared_future<void> entered_future_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool entered_ = false;
    bool released_ = false;
};

class TestHttpServer {
public:
    TestHttpServer();
    ~TestHttpServer();

    TestHttpServer(const TestHttpServer&) = delete;
    TestHttpServer& operator=(const TestHttpServer&) = delete;

    // Binds 127.0.0.1. Port 0 selects an ephemeral port.
    bool Start(int port = 0);
    bool StartHttps(int port = 0);
    void Stop();

    bool valid() const;
    bool tls() const;
    int port() const;
    std::string base_url() const;
    std::string url(const std::string& path) const;

    // PEM certificate to trust through SimpleHttpClient::SetCaBundleFile().
    const std::string& certificate_pem() const;

    void On(const std::string& path, HttpRequestHandler handler);
    void RemoveRoute(const std::string& path);

    std::vector<HttpRequest> requests() const;
    void ClearRequests();

    // Gates created by the server are released automatically in Stop(), so a
    // blocked handler cannot prevent server teardown.
    std::shared_ptr<RequestGate> CreateGate();
    void ReleaseAllGates();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// Routes used by the original integration suite:
// /ok /echo-header /post /slow /redirect /status /close.
void InstallDefaultRoutes(TestHttpServer& server);

} // namespace test_support

#endif // SIMPLE_HTTP_CLIENT_TEST_SUPPORT_TEST_HTTP_SERVER_H_
