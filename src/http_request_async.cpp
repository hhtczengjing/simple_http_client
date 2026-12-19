//
// Internal Asynchronous HTTP Request Implementation
//

#include "../include_internal/http_request_async.h"
#include "http_operation.h"
#include "http_trans_thread.h"

#include <simple_http_client/curl_http_request.h>
#include <simple_http_client/simple_http_client.h>

#include <atomic>
#include <memory>
#include <string>

namespace simple_http_client {

extern std::atomic<long> g_timeout_ms;

void HttpRequestAsync::Execute(
    const std::string& url,
    const std::map<std::string, std::string>* headers,
    const std::map<std::string, std::string>* params,
    bool is_post,
    const AsyncCallback& callback) {
    if (!callback)
        return;

    auto state = std::make_shared<HttpOperationState>();
    state->callback = callback;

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
            // Match the synchronous API: form parameters are URL-encoded,
            // not multipart/form-data.
            const std::string body = EncodeFormRequestBody(*params);
            request->SetPostFields(body.data(), body.size());
        }

        request->SetTimeout(
            g_timeout_ms.load(std::memory_order_relaxed));
        request->SetCaBundleFile(SimpleHttpClient::GetCaBundleFile());

        if (!net::HttpTransThread::GetInstance().AddSession(request)) {
            // GCOVR_EXCL_START: transport startup failure requires init fault injection.
            CompleteHttpOperation(state, nullptr, false, CURLE_FAILED_INIT);
            // GCOVR_EXCL_STOP
        }
    } catch (const std::exception& error) {
        // GCOVR_EXCL_START: allocation/exception during async startup.
        HttpResponse response;
        response.error_message = error.what();
        try {
            callback(response);
        } catch (...) {
        }
        // GCOVR_EXCL_STOP
    } catch (...) {
        // GCOVR_EXCL_START: unknown allocation/exception during async startup.
        HttpResponse response;
        response.error_message = "Unknown error starting async request";
        try {
            callback(response);
        } catch (...) {
        }
        // GCOVR_EXCL_STOP
    }
}

void HttpRequestAsync::ExecuteDetailed(
    const std::string& url,
    const std::map<std::string, std::string>* headers,
    const std::map<std::string, std::string>* params,
    bool is_post,
    const AsyncCallback& callback) {
    Execute(url, headers, params, is_post, callback);
}

} // namespace simple_http_client
