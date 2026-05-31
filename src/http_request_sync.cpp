//
// Internal Synchronous HTTP Request Implementation

#include "../include_internal/http_request_sync.h"
#include <simple_http_client/curl_http_request.h>
#include <simple_http_client/libuv_message_loop.h>
#include <simple_http_client/session_manager.h>

#include <curl/curl.h>
#include <sstream>
#include <chrono>

namespace simple_http_client {

// Forward declaration for timeout value
extern long g_timeout_ms;

// Helper function to URL-encode parameters
static std::string UrlEncode(const std::string& str) {
    std::string result;
    CURL* curl = curl_easy_init();
    if (curl) {
        char* encoded = curl_easy_escape(curl, str.c_str(), str.length());
        if (encoded) {
            result = encoded;
            curl_free(encoded);
        }
        curl_easy_cleanup(curl);
    }
    return result;
}

// Helper function to encode form parameters
static std::string EncodeFormParams(const std::map<std::string, std::string>& params) {
    std::ostringstream oss;
    bool first = true;

    for (const auto& param : params) {
        if (!first) oss << "&";
        oss << UrlEncode(param.first) << "=" << UrlEncode(param.second);
        first = false;
    }

    return oss.str();
}

HttpRequestSync::HttpRequestSync()
    : response_(), mutex_(), cv_(), completed_(false) {
}

// Execute request synchronously
HttpRequestSync::Response HttpRequestSync::Execute(
    const std::string& url,
    const std::map<std::string, std::string>* headers,
    const std::map<std::string, std::string>* params,
    bool is_post,
    const std::string* save_path) {

    // Create message loop for this thread
    auto message_loop = std::make_shared<net::LibuvMessagePump>();

    // Create session manager
    auto session_manager = net::CreateSessionManager(message_loop);
    session_manager->Initialize();

    // Create HTTP request
    auto request = std::make_shared<net::CurlHttpRequest>(
        url,
        [this](const std::shared_ptr<std::string>& content, bool error, int code) {
            this->OnRequestComplete(content, error, code);
        },
        nullptr, // progress callback
        nullptr, // speed callback
        nullptr, // transfer callback
        is_post
    );

    // Add headers if provided
    if (headers) {
        for (const auto& header : *headers) {
            request->AddHeaderField(header.first, header.second);
        }
    }

    // Add form parameters if POST
    if (is_post && params) {
        for (const auto& param : *params) {
            request->AddForm(param.first.c_str(), param.second.c_str());
        }
    }

    // Set timeout
    request->SetTimeout(g_timeout_ms);

    // Add session to manager for processing
    session_manager->AddSession(request);

    // Wait for completion with timeout
    std::unique_lock<std::mutex> lock(mutex_);
    if (!cv_.wait_for(lock, std::chrono::milliseconds(g_timeout_ms + 5000),
                     [this]() { return completed_; })) {
        response_.error_message = "Request timeout";
    }

    session_manager->Shutdown();
    return response_;
}

// Callback when request completes
void HttpRequestSync::OnRequestComplete(const std::shared_ptr<std::string>& content,
                      bool error, int code) {
    std::unique_lock<std::mutex> lock(mutex_);

    response_.status_code = code;
    response_.curl_code = static_cast<CURLcode>(code);

    if (content) {
        response_.body = *content;
    }

    if (error) {
        response_.error_message = "HTTP request failed with code: " + std::to_string(code);
    }

    completed_ = true;
    cv_.notify_one();
}

} // namespace simple_http_client
