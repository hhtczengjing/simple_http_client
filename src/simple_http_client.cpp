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

#include <atomic>
#include <cctype>
#include <climits>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>

namespace simple_http_client {

// Static timeout (default 30 seconds). Atomic because requests may read it
// concurrently with SetTimeout().
std::atomic<long> g_timeout_ms{30000};

std::mutex g_ca_bundle_mutex;
std::string g_ca_bundle_file;

namespace {

struct CurlEasyDeleter {
    void operator()(CURL* curl) const noexcept {
        if (curl != nullptr)
            curl_easy_cleanup(curl);
    }
};

struct CurlSlistDeleter {
    void operator()(curl_slist* list) const noexcept {
        if (list != nullptr)
            curl_slist_free_all(list);
    }
};

using CurlEasyPtr = std::unique_ptr<CURL, CurlEasyDeleter>;
using CurlSlistPtr = std::unique_ptr<curl_slist, CurlSlistDeleter>;

void EnsureCurlGlobalInit() {
    static std::once_flag init_flag;
    std::call_once(init_flag, []() {
        // libcurl documents that this should be called at least once before
        // using the easy interface. Do not call curl_global_cleanup() per
        // request: other users of the process may still rely on libcurl.
        curl_global_init(CURL_GLOBAL_DEFAULT);
    });
}

bool AsciiEqualIgnoreCase(const std::string& left, const char* right) {
    size_t length = 0;
    while (right[length] != '\0')
        ++length;
    if (left.size() != length)
        return false;
    for (size_t i = 0; i < length; ++i) {
        const unsigned char a = static_cast<unsigned char>(left[i]);
        const unsigned char b = static_cast<unsigned char>(right[i]);
        if (std::tolower(a) != std::tolower(b))
            return false;
    }
    return true;
}

bool HasHeader(const std::map<std::string, std::string>& headers,
               const char* name) {
    for (const auto& header : headers) {
        if (AsciiEqualIgnoreCase(header.first, name))
            return true;
    }
    return false;
}

bool AppendHeader(CurlSlistPtr& header_list, const std::string& line) {
    curl_slist* old_head = header_list.release();
    curl_slist* new_head = curl_slist_append(old_head, line.c_str());
    if (new_head == nullptr) {
        // The old list is still valid when append fails.
        header_list.reset(old_head);
        return false;
    }
    // On success old_head is linked into new_head and must not be freed
    // separately.
    header_list.reset(new_head);
    return true;
}

std::string TrimHeaderValue(const char* data, size_t length) {
    size_t begin = 0;
    while (begin < length && (data[begin] == ' ' || data[begin] == '\t'))
        ++begin;

    size_t end = length;
    while (end > begin &&
           (data[end - 1] == '\r' || data[end - 1] == '\n' ||
            data[end - 1] == ' ' || data[end - 1] == '\t')) {
        --end;
    }
    return std::string(data + begin, end - begin);
}

struct EasyResponseContext {
    std::string body;
    std::map<std::string, std::string> headers;
};

size_t WriteBodyCallback(char* ptr, size_t size, size_t nmemb,
                         void* userdata) noexcept {
    try {
        if (ptr == nullptr || userdata == nullptr)
            return 0;
        if (size != 0 && nmemb > std::string().max_size() / size)
            return 0;

        const size_t bytes = size * nmemb;
        auto* response = static_cast<EasyResponseContext*>(userdata);
        response->body.append(ptr, bytes);
        return bytes;
    } catch (...) {
        // Exceptions must never cross into libcurl's C callback stack.
        return 0;
    }
}

size_t WriteHeaderCallback(char* ptr, size_t size, size_t nmemb,
                           void* userdata) noexcept {
    try {
        if (ptr == nullptr || userdata == nullptr)
            return 0;
        if (size != 0 && nmemb > std::string().max_size() / size)
            return 0;

        const size_t bytes = size * nmemb;
        auto* response = static_cast<EasyResponseContext*>(userdata);

        // A new status line starts a new response (for example after a
        // redirect). Only headers from the final response are retained.
        if (bytes >= 5 && std::memcmp(ptr, "HTTP/", 5) == 0) {
            response->headers.clear();
            return bytes;
        }

        const size_t colon = [&]() {
            for (size_t i = 0; i < bytes; ++i) {
                if (ptr[i] == ':')
                    return i;
            }
            return bytes;
        }();

        if (colon < bytes) {
            std::string name = TrimHeaderValue(ptr, colon);
            std::string value = TrimHeaderValue(ptr + colon + 1,
                                                bytes - colon - 1);
            if (!name.empty())
                response->headers[name] = std::move(value);
        }
        return bytes;
    } catch (...) {
        return 0;
    }
}

std::string UrlEncode(CURL* curl, const std::string& value) {
    if (curl == nullptr || value.size() > static_cast<size_t>(INT_MAX))
        return {};

    char* encoded = curl_easy_escape(curl, value.c_str(),
                                     static_cast<int>(value.size()));
    if (encoded == nullptr)
        return {};

    std::string result(encoded);
    curl_free(encoded);
    return result;
}

std::string EncodeFormParams(
    const std::map<std::string, std::string>& params) {
    EnsureCurlGlobalInit();
    CurlEasyPtr curl(curl_easy_init());
    if (!curl)
        return {};

    std::ostringstream output;
    bool first = true;
    for (const auto& param : params) {
        if (!first)
            output << '&';
        first = false;
        output << UrlEncode(curl.get(), param.first)
              << '='
              << UrlEncode(curl.get(), param.second);
    }
    return output.str();
}

HttpResponse PerformEasyRequest(
    const std::string& url,
    const std::map<std::string, std::string>* headers,
    const std::string* post_data) {
    HttpResponse response;
    EnsureCurlGlobalInit();

    // Declare the slist before the easy handle so that during stack unwinding
    // the easy handle is destroyed first and the slist remains alive while
    // libcurl can still reference it.
    CurlSlistPtr header_list;
    CurlEasyPtr curl(curl_easy_init());
    if (!curl) {
        response.error_message = "Failed to initialize CURL";
        return response;
    }

    try {
        EasyResponseContext response_context;
        char error_buffer[CURL_ERROR_SIZE] = {};

        curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT_MS,
                         g_timeout_ms.load(std::memory_order_relaxed));
        curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl.get(), CURLOPT_MAXREDIRS, 20L);
        curl_easy_setopt(curl.get(), CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl.get(), CURLOPT_ERRORBUFFER, error_buffer);

        const std::string ca_bundle = []() {
            std::lock_guard<std::mutex> lock(g_ca_bundle_mutex);
            return g_ca_bundle_file;
        }();
        if (!ca_bundle.empty()) {
            curl_easy_setopt(curl.get(), CURLOPT_CAINFO, ca_bundle.c_str());
        }

        curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION,
                         &WriteBodyCallback);
        curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response_context);
        curl_easy_setopt(curl.get(), CURLOPT_HEADERFUNCTION,
                         &WriteHeaderCallback);
        curl_easy_setopt(curl.get(), CURLOPT_HEADERDATA, &response_context);

        if (post_data != nullptr) {
            curl_easy_setopt(curl.get(), CURLOPT_POST, 1L);
            curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS,
                             post_data->data());
            curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE_LARGE,
                             static_cast<curl_off_t>(post_data->size()));
        }

        if (headers != nullptr) {
            for (const auto& header : *headers) {
                if (!AppendHeader(header_list,
                                  header.first + ": " + header.second)) {
                    response.error_message = "Failed to allocate HTTP header";
                    curl.reset();
                    return response;
                }
            }
        }

        if (post_data != nullptr &&
            (headers == nullptr ||
             !HasHeader(*headers, "Content-Type"))) {
            if (!AppendHeader(
                    header_list,
                    "Content-Type: application/x-www-form-urlencoded")) {
                response.error_message = "Failed to allocate HTTP header";
                curl.reset();
                return response;
            }
        }

        if (header_list)
            curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER,
                             header_list.get());

        const CURLcode result = curl_easy_perform(curl.get());

        long http_code = 0;
        curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);
        response.status_code = static_cast<int>(http_code);
        response.body = std::move(response_context.body);
        response.headers = std::move(response_context.headers);

        if (result != CURLE_OK) {
            response.error_message =
                error_buffer[0] != '\0'
                    ? std::string(error_buffer)
                    : std::string(curl_easy_strerror(result));
        }

        // Clean up the easy handle before the header slist is destroyed.
        curl.reset();
        return response;
    } catch (const std::exception& error) {
        response.error_message = error.what();
        curl.reset();
        return response;
    } catch (...) {
        response.error_message = "Unknown exception during HTTP request";
        curl.reset();
        return response;
    }
}

std::string BodyOrThrow(const HttpResponse& response, const char* method) {
    if (!response.IsSuccess() || response.HasError()) {
        throw std::runtime_error(
            std::string("HTTP ") + method + " failed: " +
            (response.HasError()
                 ? response.error_message
                 : "Status code " + std::to_string(response.status_code)));
    }
    return response.body;
}

} // namespace

// Simple GET request
std::string SimpleHttpClient::Get(const std::string& url) {
    return BodyOrThrow(GetDetailed(url), "GET");
}

// GET with custom headers
std::string SimpleHttpClient::GetWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers) {
    return BodyOrThrow(PerformEasyRequest(url, &headers, nullptr), "GET");
}

// Simple POST with form parameters
std::string SimpleHttpClient::Post(
    const std::string& url,
    const std::map<std::string, std::string>& params) {
    return BodyOrThrow(PostDetailed(url, params), "POST");
}

// POST with custom headers
std::string SimpleHttpClient::PostWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params) {
    return BodyOrThrow(PostDetailedWithHeaders(url, headers, params), "POST");
}

// Download file to disk
bool SimpleHttpClient::Download(const std::string& url,
                                const std::string& save_path) {
    try {
        HttpResponse response = GetDetailed(url);
        if (!response.IsSuccess() || response.HasError())
            return false;

        std::ofstream file(save_path, std::ios::binary | std::ios::trunc);
        if (!file.is_open())
            return false;

        file.write(response.body.data(),
                   static_cast<std::streamsize>(response.body.size()));
        file.close();
        return file.good();
    } catch (const std::exception&) {
        return false;
    }
}

// Get detailed response
HttpResponse SimpleHttpClient::GetDetailed(const std::string& url) {
    return PerformEasyRequest(url, nullptr, nullptr);
}

// POST detailed
HttpResponse SimpleHttpClient::PostDetailed(
    const std::string& url,
    const std::map<std::string, std::string>& params) {
    const std::string post_data = EncodeFormParams(params);
    return PerformEasyRequest(url, nullptr, &post_data);
}

// POST detailed with headers
HttpResponse SimpleHttpClient::PostDetailedWithHeaders(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::map<std::string, std::string>& params) {
    const std::string post_data = EncodeFormParams(params);
    return PerformEasyRequest(url, &headers, &post_data);
}

// Set timeout
void SimpleHttpClient::SetTimeout(long timeout_ms) {
    g_timeout_ms.store(timeout_ms, std::memory_order_relaxed);
}

// Get timeout
long SimpleHttpClient::GetTimeout() {
    return g_timeout_ms.load(std::memory_order_relaxed);
}

void SimpleHttpClient::SetCaBundleFile(const std::string& ca_file) {
    std::lock_guard<std::mutex> lock(g_ca_bundle_mutex);
    g_ca_bundle_file = ca_file;
}

std::string SimpleHttpClient::GetCaBundleFile() {
    std::lock_guard<std::mutex> lock(g_ca_bundle_mutex);
    return g_ca_bundle_file;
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
