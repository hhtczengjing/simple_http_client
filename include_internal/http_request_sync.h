//
// Internal Synchronous HTTP Request Implementation
// This header is only used internally by SimpleHttpClient

#ifndef LIBNETCLIENT_INTERNAL_HTTP_REQUEST_SYNC_H_
#define LIBNETCLIENT_INTERNAL_HTTP_REQUEST_SYNC_H_

#include <string>
#include <map>
#include <memory>
#include <mutex>
#include <condition_variable>
#include <curl/curl.h>

namespace simple_http_client {

// Helper class for synchronous HTTP operations
class HttpRequestSync {
public:
    struct Response {
        int status_code = 0;
        std::string body;
        std::map<std::string, std::string> headers;
        std::string error_message;
        bool completed = false;
        CURLcode curl_code = CURL_LAST;
    };

    HttpRequestSync();
    virtual ~HttpRequestSync() = default;

    // Execute request synchronously
    Response Execute(const std::string& url,
                    const std::map<std::string, std::string>* headers = nullptr,
                    const std::map<std::string, std::string>* params = nullptr,
                    bool is_post = false,
                    const std::string* save_path = nullptr);

    // Callback when request completes
    void OnRequestComplete(const std::shared_ptr<std::string>& content,
                          bool error, int code);

private:
    Response response_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool completed_;
};

} // namespace simple_http_client

#endif // LIBNETCLIENT_INTERNAL_HTTP_REQUEST_SYNC_H_
