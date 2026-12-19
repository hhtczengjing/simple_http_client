#ifndef SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_CALLBACK_DISPATCHER_H_
#define SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_CALLBACK_DISPATCHER_H_

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace net {

// Serializes user callbacks away from the curl/libuv thread. Callbacks may
// therefore call the synchronous SimpleHttpClient API without blocking the
// HTTP transport loop.
class HttpCallbackDispatcher {
public:
    HttpCallbackDispatcher();
    ~HttpCallbackDispatcher();

    void Post(std::function<void()> callback);
    void Stop();

private:
    void Run();

    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<std::function<void()>> callbacks_;
    bool stopping_ = false;
    std::thread thread_;
};

} // namespace net

#endif // SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_CALLBACK_DISPATCHER_H_
