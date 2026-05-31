//
// Internal Asynchronous HTTP Request Implementation
// This header is only used internally by SimpleHttpClient
//
// Implementation notes:
// - Uses libuv's uv_queue_work() for thread pool management
// - Avoids std::thread for better resource management
// - Supports safe callback handling with proper lifetime management

#ifndef LIBNETCLIENT_INTERNAL_HTTP_REQUEST_ASYNC_H_
#define LIBNETCLIENT_INTERNAL_HTTP_REQUEST_ASYNC_H_

#include <string>
#include <map>
#include <functional>
#include <simple_http_client/http_response.h>

namespace simple_http_client {

// Callback type for async operations
// Parameters: HttpResponse (contains status_code, body, headers, error_message)
// Note: Callback is invoked in the context of libuv's event loop
using AsyncCallback = std::function<void(const HttpResponse&)>;

// Helper class for async HTTP requests - uses libuv thread pool
class HttpRequestAsync {
public:
    // Execute async HTTP request with optional headers and params
    // Uses libuv's internal thread pool to avoid thread explosion
    static void Execute(
        const std::string& url,
        const std::map<std::string, std::string>* headers,
        const std::map<std::string, std::string>* params,
        bool is_post,
        const AsyncCallback& callback);

    // Same as Execute() with same implementation
    static void ExecuteDetailed(
        const std::string& url,
        const std::map<std::string, std::string>* headers,
        const std::map<std::string, std::string>* params,
        bool is_post,
        const AsyncCallback& callback);
};

} // namespace simple_http_client

#endif // LIBNETCLIENT_INTERNAL_HTTP_REQUEST_ASYNC_H_

