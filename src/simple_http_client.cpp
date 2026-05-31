//
// Simple HTTP Client Implementation
// Phase 4 of libnetclient migration
//
// Provides a simple, user-friendly synchronous and asynchronous HTTP API

#include <simple_http_client/simple_http_client.h>
#include <simple_http_client/http_response.h>
#include "../include_internal/http_request_sync.h"
#include "../include_internal/http_request_async.h"

#include <curl/curl.h>
#include <stdexcept>
#include <sstream>
#include <fstream>
#include <string>
#include <map>

namespace simple_http_client {

// Static timeout (default 30 seconds)
long g_timeout_ms = 30000;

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

// Simple GET request
std::string SimpleHttpClient::Get(const std::string& url) {
    HttpResponse response = GetDetailed(url);

    if (!response.IsSuccess() || response.HasError()) {
        throw std::runtime_error(
            "HTTP GET failed: " +
            (response.HasError() ? response.error_message :
             "Status code " + std::to_string(response.status_code)));
    }

    return response.body;
}

// GET with custom headers
std::string SimpleHttpClient::GetWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers) {

    HttpResponse response = GetDetailed(url);

    if (!response.IsSuccess() || response.HasError()) {
        throw std::runtime_error(
            "HTTP GET failed: " +
            (response.HasError() ? response.error_message :
             "Status code " + std::to_string(response.status_code)));
    }

    return response.body;
}

// Simple POST with form parameters
std::string SimpleHttpClient::Post(
    const std::string& url,
    const std::map<std::string, std::string>& params) {

    HttpResponse response = PostDetailed(url, params);

    if (!response.IsSuccess() || response.HasError()) {
        throw std::runtime_error(
            "HTTP POST failed: " +
            (response.HasError() ? response.error_message :
             "Status code " + std::to_string(response.status_code)));
    }

    return response.body;
}

// POST with custom headers
std::string SimpleHttpClient::PostWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params) {

    HttpResponse response = PostDetailedWithHeaders(url, headers, params);

    if (!response.IsSuccess() || response.HasError()) {
        throw std::runtime_error(
            "HTTP POST failed: " +
            (response.HasError() ? response.error_message :
             "Status code " + std::to_string(response.status_code)));
    }

    return response.body;
}

// Download file to disk
bool SimpleHttpClient::Download(const std::string& url, const std::string& save_path) {
    try {
        HttpResponse response = GetDetailed(url);

        if (!response.IsSuccess() || response.HasError()) {
            return false;
        }

        // Write body to file
        std::ofstream file(save_path, std::ios::binary);
        if (!file.is_open()) {
            return false;
        }

        file.write(response.body.c_str(), response.body.size());
        file.close();

        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// Get detailed response
HttpResponse SimpleHttpClient::GetDetailed(const std::string& url) {
    try {
        // Create a simple HTTP request using curl directly
        CURL* curl = curl_easy_init();
        if (!curl) {
            HttpResponse response;
            response.error_message = "Failed to initialize CURL";
            return response;
        }

        std::string response_body;
        std::string response_headers;

        // Set up write callbacks
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, g_timeout_ms);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
            [](void* contents, size_t size, size_t nmemb, void* userp) -> size_t {
                std::string* body = static_cast<std::string*>(userp);
                body->append(static_cast<char*>(contents), size * nmemb);
                return size * nmemb;
            });
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);

        // Perform request
        CURLcode res = curl_easy_perform(curl);

        HttpResponse response;
        response.body = response_body;

        if (res != CURLE_OK) {
            response.error_message = curl_easy_strerror(res);
        } else {
            long http_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
            response.status_code = http_code;
        }

        curl_easy_cleanup(curl);
        return response;

    } catch (const std::exception& e) {
        HttpResponse response;
        response.error_message = e.what();
        return response;
    }
}

// POST detailed
HttpResponse SimpleHttpClient::PostDetailed(
    const std::string& url,
    const std::map<std::string, std::string>& params) {

    try {
        CURL* curl = curl_easy_init();
        if (!curl) {
            HttpResponse response;
            response.error_message = "Failed to initialize CURL";
            return response;
        }

        std::string post_data = EncodeFormParams(params);
        std::string response_body;

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, g_timeout_ms);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_data.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
            [](void* contents, size_t size, size_t nmemb, void* userp) -> size_t {
                std::string* body = static_cast<std::string*>(userp);
                body->append(static_cast<char*>(contents), size * nmemb);
                return size * nmemb;
            });
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);

        // Set content-type header for form data
        struct curl_slist* headers = nullptr;
        headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        CURLcode res = curl_easy_perform(curl);

        HttpResponse response;
        response.body = response_body;

        if (res != CURLE_OK) {
            response.error_message = curl_easy_strerror(res);
        } else {
            long http_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
            response.status_code = http_code;
        }

        if (headers) {
            curl_slist_free_all(headers);
        }
        curl_easy_cleanup(curl);

        return response;

    } catch (const std::exception& e) {
        HttpResponse response;
        response.error_message = e.what();
        return response;
    }
}

// POST detailed with headers
HttpResponse SimpleHttpClient::PostDetailedWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params) {

    try {
        CURL* curl = curl_easy_init();
        if (!curl) {
            HttpResponse response;
            response.error_message = "Failed to initialize CURL";
            return response;
        }

        std::string post_data = EncodeFormParams(params);
        std::string response_body;

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, g_timeout_ms);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_data.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
            [](void* contents, size_t size, size_t nmemb, void* userp) -> size_t {
                std::string* body = static_cast<std::string*>(userp);
                body->append(static_cast<char*>(contents), size * nmemb);
                return size * nmemb;
            });
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);

        // Set up headers
        struct curl_slist* curl_headers = nullptr;
        curl_headers = curl_slist_append(curl_headers, "Content-Type: application/x-www-form-urlencoded");

        for (const auto& header : headers) {
            std::string header_line = header.first + ": " + header.second;
            curl_headers = curl_slist_append(curl_headers, header_line.c_str());
        }

        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_headers);

        CURLcode res = curl_easy_perform(curl);

        HttpResponse response;
        response.body = response_body;

        if (res != CURLE_OK) {
            response.error_message = curl_easy_strerror(res);
        } else {
            long http_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
            response.status_code = http_code;
        }

        if (curl_headers) {
            curl_slist_free_all(curl_headers);
        }
        curl_easy_cleanup(curl);

        return response;

    } catch (const std::exception& e) {
        HttpResponse response;
        response.error_message = e.what();
        return response;
    }
}

// Set timeout
void SimpleHttpClient::SetTimeout(long timeout_ms) {
    g_timeout_ms = timeout_ms;
}

// Get timeout
long SimpleHttpClient::GetTimeout() {
    return g_timeout_ms;
}

// Async GET request
void SimpleHttpClient::GetAsync(
    const std::string& url,
    const AsyncCallback& callback) {
    HttpRequestAsync::Execute(url, nullptr, nullptr, false, callback);
}

// Async GET with custom headers
void SimpleHttpClient::GetAsyncWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const AsyncCallback& callback) {
    HttpRequestAsync::Execute(url, &headers, nullptr, false, callback);
}

// Async POST request
void SimpleHttpClient::PostAsync(
    const std::string& url,
    const std::map<std::string, std::string>& params,
    const AsyncCallback& callback) {
    HttpRequestAsync::Execute(url, nullptr, &params, true, callback);
}

// Async POST with custom headers
void SimpleHttpClient::PostAsyncWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params,
    const AsyncCallback& callback) {
    HttpRequestAsync::Execute(url, &headers, &params, true, callback);
}

// Async GET with detailed response
void SimpleHttpClient::GetAsyncDetailed(
    const std::string& url,
    const AsyncCallback& callback) {
    HttpRequestAsync::ExecuteDetailed(url, nullptr, nullptr, false, callback);
}

// Async POST with detailed response
void SimpleHttpClient::PostAsyncDetailed(
    const std::string& url,
    const std::map<std::string, std::string>& params,
    const AsyncCallback& callback) {
    HttpRequestAsync::ExecuteDetailed(url, nullptr, &params, true, callback);
}

// Async POST with custom headers and detailed response
void SimpleHttpClient::PostAsyncDetailedWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params,
    const AsyncCallback& callback) {
    HttpRequestAsync::ExecuteDetailed(url, &headers, &params, true, callback);
}

} // namespace simple_http_client
