//
// Internal Synchronous HTTP Request Implementation
//

#include "http_request_sync.h"
#include "http_operation.h"
#include "http_trans_thread.h"

#include <simple_http_client/curl_http_request.h>
#include <simple_http_client/simple_http_client.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <limits>
#include <memory>
#include <mutex>

namespace simple_http_client {

extern std::atomic<long> g_timeout_ms;

HttpRequestSync::Response HttpRequestSync::Execute(
    const std::string& url,
    const std::map<std::string, std::string>* headers,
    const std::map<std::string, std::string>* params,
    bool is_post,
    const std::string* save_path) {
    (void)save_path; // Streaming downloads are handled by CurlHttpRequest.

    Response result;
    auto state = std::make_shared<HttpOperationState>();

    try {
        auto request = std::make_shared<net::CurlHttpRequest>(
            url,
            [state](const std::shared_ptr<std::string>& content,
                    bool succeeded,
                    int code) {
                CompleteHttpOperation(state, content, succeeded, code);
            },
            nullptr,
            nullptr,
            nullptr,
            is_post);
        state->request = request;

        if (headers != nullptr) {
            for (const auto& header : *headers)
                request->AddHeaderField(header.first, header.second);
        }
        if (is_post && params != nullptr) {
            const std::string body = EncodeFormRequestBody(*params);
            request->SetPostFields(body.data(), body.size());
        }

        const long timeout_ms =
            g_timeout_ms.load(std::memory_order_relaxed);
        request->SetTimeout(timeout_ms);
        request->SetCaBundleFile(SimpleHttpClient::GetCaBundleFile());

        if (!net::HttpTransThread::GetInstance().AddSession(request)) {
            result.error_message = "HTTP transport unavailable";
            result.curl_code = CURLE_FAILED_INIT;
            return result;
        }

        auto wait_duration = std::chrono::milliseconds(35000);
        if (timeout_ms > 0) {
            const long long timeout = static_cast<long long>(timeout_ms);
            const long long grace = 5000;
            const long long maximum = 24LL * 60 * 60 * 1000;
            wait_duration = std::chrono::milliseconds(
                std::min(maximum, timeout > maximum - grace
                                      ? maximum
                                      : timeout + grace));
        }

        bool completed = false;
        {
            std::unique_lock<std::mutex> lock(state->mutex);
            state->cv.wait_for(lock, wait_duration, [&state]() {
                return state->completed;
            });
            completed = state->completed;
            if (completed) {
                result.status_code = state->response.status_code;
                result.body = state->response.body;
                result.headers = state->response.headers;
                result.error_message = state->response.error_message;
                result.completed = true;
                result.curl_code = request->curl_result();
            }
        }

        if (!completed) {
            result.error_message = "Request timeout";
            result.curl_code = CURLE_OPERATION_TIMEDOUT;
            // The operation state is independently owned by the request's
            // completion callback, so a late completion cannot touch this
            // stack object. Cancellation is best-effort and asynchronous.
            net::HttpTransThread::GetInstance().RemoveSession(request);
        }
    } catch (const std::exception& error) {
        // GCOVR_EXCL_START: allocation/exception during synchronous startup.
        result.error_message = error.what();
        // GCOVR_EXCL_STOP
    } catch (...) {
        // GCOVR_EXCL_START: unknown allocation/exception during synchronous startup.
        result.error_message = "Unknown error during HTTP request";
        // GCOVR_EXCL_STOP
    }

    return result;
}

} // namespace simple_http_client
