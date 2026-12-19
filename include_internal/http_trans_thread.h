#ifndef SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_TRANS_THREAD_H_
#define SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_TRANS_THREAD_H_

#include <memory>
#include <mutex>

namespace net {

class CurlNetworkSession;
class CurlNetworkSessionManager;
class HttpTaskRunner;
class HttpCallbackDispatcher;

// Process-wide HTTP transport thread used by SimpleHttpClient's asynchronous
// API. The manager and its curl multi handle live for the whole lifetime of
// the thread; individual requests are added/removed without tearing the
// loop down after every request.
class HttpTransThread {
public:
    static HttpTransThread& GetInstance();

    HttpTransThread(const HttpTransThread&) = delete;
    HttpTransThread& operator=(const HttpTransThread&) = delete;

    bool Start();
    void Stop();

    bool AddSession(const std::shared_ptr<CurlNetworkSession>& session);
    void RemoveSession(const std::shared_ptr<CurlNetworkSession>& session);

    std::shared_ptr<HttpTaskRunner> runner() const;
    std::shared_ptr<HttpCallbackDispatcher> callback_dispatcher() const;

private:
    HttpTransThread();
    ~HttpTransThread();

    mutable std::mutex mutex_;
    std::shared_ptr<HttpTaskRunner> runner_;
    std::shared_ptr<CurlNetworkSessionManager> manager_;
    std::shared_ptr<HttpCallbackDispatcher> callback_dispatcher_;
};

} // namespace net

#endif // SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_TRANS_THREAD_H_
