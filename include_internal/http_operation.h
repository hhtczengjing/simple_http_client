#ifndef SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_OPERATION_H_
#define SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_OPERATION_H_

#include <simple_http_client/http_response.h>

#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace net {
class CurlHttpRequest;
}

namespace simple_http_client {

struct HttpOperationState {
    std::mutex mutex;
    std::condition_variable cv;
    HttpResponse response;
    bool completed = false;
    std::function<void(const HttpResponse&)> callback;
    std::shared_ptr<net::CurlHttpRequest> request;
};

// Called exactly once from the request's completion path. Writes the shared
// response state, wakes synchronous waiters, and schedules the user callback
// on the callback dispatcher when one is present.
void CompleteHttpOperation(
    const std::shared_ptr<HttpOperationState>& state,
    const std::shared_ptr<std::string>& content,
    bool succeeded,
    int code);

std::map<std::string, std::string> ParseRawResponseHeaders(
    const std::string& raw_headers);

std::string EncodeFormRequestBody(
    const std::map<std::string, std::string>& params);

} // namespace simple_http_client

#endif // SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_OPERATION_H_
