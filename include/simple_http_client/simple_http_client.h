//
// Simple HTTP Client Interface
// Phase 4 of libnetclient migration
//
// This class provides a simple, user-friendly HTTP API for common tasks

#ifndef LIBNETCLIENT_SIMPLE_HTTP_CLIENT_H_
#define LIBNETCLIENT_SIMPLE_HTTP_CLIENT_H_

#include <string>
#include <map>
#include <functional>
#include <memory>
#include "http_response.h"

namespace simple_http_client {

// Callback type for async operations.
// Callbacks run on an internal callback thread, not on the curl/HTTP loop and
// not necessarily on the thread that submitted the request.
using AsyncCallback = std::function<void(const HttpResponse&)>;

class SimpleHttpClient {
public:
    // Delete constructor - this is a static utility class
    SimpleHttpClient() = delete;
    ~SimpleHttpClient() = delete;

    // Simple GET request - returns response body as string
    // Throws std::runtime_error on network errors
    static std::string Get(const std::string& url);

    // GET with custom headers
    // Throws std::runtime_error on network errors
    static std::string GetWithHeaders(
        const std::string& url,
        const std::map<std::string, std::string>& headers);

    // Simple POST with form parameters
    // Parameters are encoded as application/x-www-form-urlencoded
    // Throws std::runtime_error on network errors
    static std::string Post(
        const std::string& url,
        const std::map<std::string, std::string>& params);

    // POST with custom headers
    // Parameters are encoded as application/x-www-form-urlencoded
    // Throws std::runtime_error on network errors
    static std::string PostWithHeaders(
        const std::string& url,
        const std::map<std::string, std::string>& headers,
        const std::map<std::string, std::string>& params);

    // Download file to disk
    // Returns true on success, false on failure
    static bool Download(const std::string& url, const std::string& save_path);

    // Get detailed response with status code, headers, and body
    // Returns HttpResponse struct with all details
    // Does not throw - errors are captured in HttpResponse.error_message
    static HttpResponse GetDetailed(const std::string& url);

    // POST detailed with status code, headers, and body
    // Returns HttpResponse struct with all details
    // Does not throw - errors are captured in HttpResponse.error_message
    static HttpResponse PostDetailed(
        const std::string& url,
        const std::map<std::string, std::string>& params);

    // POST detailed with custom headers
    // Returns HttpResponse struct with all details
    // Does not throw - errors are captured in HttpResponse.error_message
    static HttpResponse PostDetailedWithHeaders(
        const std::string& url,
        const std::map<std::string, std::string>& headers,
        const std::map<std::string, std::string>& params);

    // Set request timeout in milliseconds (default: 30000ms)
    static void SetTimeout(long timeout_ms);

    // Get current request timeout in milliseconds
    static long GetTimeout();

    // Set a PEM CA bundle used to verify HTTPS peers. An empty path restores
    // libcurl's default trust store. This is useful for private/test CAs.
    static void SetCaBundleFile(const std::string& ca_file);
    static std::string GetCaBundleFile();

    // ========================================================================
    // Asynchronous API - Non-blocking callbacks
    // ========================================================================

    // Async GET request
    // Calls callback when response arrives or error occurs
    // callback receives HttpResponse with status_code, body, headers, error_message
    static void GetAsync(
        const std::string& url,
        const AsyncCallback& callback);

    // Async GET with custom headers
    static void GetAsyncWithHeaders(
        const std::string& url,
        const std::map<std::string, std::string>& headers,
        const AsyncCallback& callback);

    // Async POST request
    static void PostAsync(
        const std::string& url,
        const std::map<std::string, std::string>& params,
        const AsyncCallback& callback);

    // Async POST with custom headers
    static void PostAsyncWithHeaders(
        const std::string& url,
        const std::map<std::string, std::string>& headers,
        const std::map<std::string, std::string>& params,
        const AsyncCallback& callback);

    // Async GET with detailed response (status code, headers, body)
    static void GetAsyncDetailed(
        const std::string& url,
        const AsyncCallback& callback);

    // Async POST with detailed response (status code, headers, body)
    static void PostAsyncDetailed(
        const std::string& url,
        const std::map<std::string, std::string>& params,
        const AsyncCallback& callback);

    // Async POST with custom headers and detailed response
    static void PostAsyncDetailedWithHeaders(
        const std::string& url,
        const std::map<std::string, std::string>& headers,
        const std::map<std::string, std::string>& params,
        const AsyncCallback& callback);

    // Prevent copying
    SimpleHttpClient(const SimpleHttpClient&) = delete;
    SimpleHttpClient& operator=(const SimpleHttpClient&) = delete;
};

} // namespace simple_http_client

#endif // LIBNETCLIENT_SIMPLE_HTTP_CLIENT_H_
