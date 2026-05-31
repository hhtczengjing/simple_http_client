//
// Internal Asynchronous HTTP Request Implementation

#include "../include_internal/http_request_async.h"
#include "../include_internal/http_request_sync.h"
#include <simple_http_client/http_response.h>

#include <uv.h>
#include <memory>

namespace simple_http_client {

// Internal structure for async work context
struct AsyncWorkContext {
    std::string url;
    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> params;
    bool is_post;
    AsyncCallback callback;
    HttpRequestSync::Response response;
    uv_work_t req;
};

// Work callback - executed in libuv thread pool
static void AsyncWorkCallback(uv_work_t* req) {
    AsyncWorkContext* ctx = static_cast<AsyncWorkContext*>(req->data);
    try {
        HttpRequestSync sync_req;
        ctx->response = sync_req.Execute(ctx->url,
                                        &ctx->headers,
                                        &ctx->params,
                                        ctx->is_post);
    } catch (const std::exception& e) {
        ctx->response.error_message = e.what();
    }
}

// After work callback - executed in main loop
static void AsyncAfterWorkCallback(uv_work_t* req, int status) {
    AsyncWorkContext* ctx = static_cast<AsyncWorkContext*>(req->data);

    HttpResponse result;
    result.status_code = ctx->response.status_code;
    result.body = ctx->response.body;
    result.headers = ctx->response.headers;
    result.error_message = ctx->response.error_message;

    if (status != 0) {
        result.error_message = "Async work cancelled or failed";
    }

    try {
        ctx->callback(result);
    } catch (const std::exception& e) {
        // Callback execution failed, silently ignore
    }

    delete ctx;
}

// Helper function to execute async request
void HttpRequestAsync::Execute(
    const std::string& url,
    const std::map<std::string, std::string>* headers,
    const std::map<std::string, std::string>* params,
    bool is_post,
    const AsyncCallback& callback) {

    AsyncWorkContext* ctx = new AsyncWorkContext();
    ctx->url = url;
    if (headers) {
        ctx->headers = *headers;
    }
    if (params) {
        ctx->params = *params;
    }
    ctx->is_post = is_post;
    ctx->callback = callback;
    ctx->req.data = ctx;

    // Queue work to libuv thread pool
    uv_loop_t* loop = uv_default_loop();
    if (uv_queue_work(loop, &ctx->req, AsyncWorkCallback, AsyncAfterWorkCallback) != 0) {
        // If queue failed, execute the error callback
        HttpResponse result;
        result.error_message = "Failed to queue async work";
        try {
            callback(result);
        } catch (const std::exception& e) {
            // Callback execution failed, silently ignore
        }
        delete ctx;
    }
}

void HttpRequestAsync::ExecuteDetailed(
    const std::string& url,
    const std::map<std::string, std::string>* headers,
    const std::map<std::string, std::string>* params,
    bool is_post,
    const AsyncCallback& callback) {

    // Same implementation as Execute for consistency
    Execute(url, headers, params, is_post, callback);
}

} // namespace simple_http_client

