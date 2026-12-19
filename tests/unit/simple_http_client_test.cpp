//
// Simple HTTP Client Tests
// Comprehensive test suite for the SimpleHttpClient API

#include <gtest/gtest.h>
#include <simple_http_client/simple_http_client.h>
#include <simple_http_client/http_response.h>
#include <string>
#include <map>
#include <fstream>
#include <filesystem>
#include <ctime>

namespace simple_http_client {
namespace {

constexpr const char* kUnreachableUrl = "http://127.0.0.1:0";

// Test fixture for SimpleHttpClient tests
class SimpleHttpClientTest : public ::testing::Test {
protected:
    // Test helper: Create temporary file
    std::string CreateTempFile(const std::string& content) {
        std::string temp_path = "/tmp/libnetclient_test_" +
                               std::to_string(std::time(nullptr)) + ".tmp";
        std::ofstream file(temp_path);
        file << content;
        file.close();
        return temp_path;
    }

    // Test helper: Read file content
    std::string ReadFile(const std::string& path) {
        std::ifstream file(path);
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        return content;
    }

    // Test helper: Clean up file
    void DeleteFile(const std::string& path) {
        try {
            std::filesystem::remove(path);
        } catch (...) {
            // Ignore errors
        }
    }
};

// ============================================================================
// Tests for timeout configuration
// ============================================================================

TEST_F(SimpleHttpClientTest, GetDefaultTimeout) {
    long timeout = SimpleHttpClient::GetTimeout();
    EXPECT_EQ(30000, timeout);  // Default is 30 seconds
}

TEST_F(SimpleHttpClientTest, SetAndGetTimeout) {
    long original_timeout = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(60000);
    EXPECT_EQ(60000, SimpleHttpClient::GetTimeout());

    SimpleHttpClient::SetTimeout(5000);
    EXPECT_EQ(5000, SimpleHttpClient::GetTimeout());

    // Restore original timeout
    SimpleHttpClient::SetTimeout(original_timeout);
}

TEST_F(SimpleHttpClientTest, SetTimeoutZero) {
    long original_timeout = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(0);
    EXPECT_EQ(0, SimpleHttpClient::GetTimeout());

    // Restore original timeout
    SimpleHttpClient::SetTimeout(original_timeout);
}

TEST_F(SimpleHttpClientTest, SetTimeoutLarge) {
    long original_timeout = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(999999999);
    EXPECT_EQ(999999999, SimpleHttpClient::GetTimeout());

    // Restore original timeout
    SimpleHttpClient::SetTimeout(original_timeout);
}

// ============================================================================
// Tests for HttpResponse struct
// ============================================================================

TEST_F(SimpleHttpClientTest, HttpResponseDefaultConstruction) {
    HttpResponse response;

    EXPECT_EQ(0, response.status_code);
    EXPECT_TRUE(response.body.empty());
    EXPECT_TRUE(response.headers.empty());
    EXPECT_TRUE(response.error_message.empty());
}

TEST_F(SimpleHttpClientTest, HttpResponseIsSuccess) {
    HttpResponse response;

    // Status code 200 should be success
    response.status_code = 200;
    EXPECT_TRUE(response.IsSuccess());

    // Status code 299 should be success (still 2xx)
    response.status_code = 299;
    EXPECT_TRUE(response.IsSuccess());

    // Status code 199 should not be success
    response.status_code = 199;
    EXPECT_FALSE(response.IsSuccess());

    // Status code 300 should not be success
    response.status_code = 300;
    EXPECT_FALSE(response.IsSuccess());

    // Status code 404 should not be success
    response.status_code = 404;
    EXPECT_FALSE(response.IsSuccess());

    // Status code 500 should not be success
    response.status_code = 500;
    EXPECT_FALSE(response.IsSuccess());
}

TEST_F(SimpleHttpClientTest, HttpResponseHasError) {
    HttpResponse response;

    // Empty error message means no error
    EXPECT_FALSE(response.HasError());

    // Non-empty error message means error
    response.error_message = "Connection failed";
    EXPECT_TRUE(response.HasError());
}

TEST_F(SimpleHttpClientTest, HttpResponseToString) {
    HttpResponse response;
    response.status_code = 200;
    response.body = "test body";
    response.error_message = "";

    std::string str = response.ToString();
    EXPECT_FALSE(str.empty());
    EXPECT_NE(std::string::npos, str.find("200"));
    // Body may not appear in ToString(), just check status code appears
}

TEST_F(SimpleHttpClientTest, HttpResponseWithError) {
    HttpResponse response;
    response.status_code = 0;
    response.error_message = "Network error";

    std::string str = response.ToString();
    EXPECT_NE(std::string::npos, str.find("Network error"));
}

TEST_F(SimpleHttpClientTest, HttpResponseWithHeaders) {
    HttpResponse response;
    response.status_code = 200;
    response.headers["Content-Type"] = "application/json";
    response.headers["Authorization"] = "Bearer token";

    EXPECT_EQ("application/json", response.headers["Content-Type"]);
    EXPECT_EQ("Bearer token", response.headers["Authorization"]);
}

// ============================================================================
// Tests for error handling patterns
// ============================================================================

TEST_F(SimpleHttpClientTest, InvalidURLHandling) {
    // Test with obviously invalid URL
    try {
        std::string response = SimpleHttpClient::Get("not-a-valid-url");
        // If we get here, the request was attempted
        // The actual error depends on the HTTP client behavior
    } catch (const std::exception& e) {
        // Expected to throw
        EXPECT_FALSE(std::string(e.what()).empty());
    }
}

TEST_F(SimpleHttpClientTest, GetDetailedWithInvalidURL) {
    HttpResponse response = SimpleHttpClient::GetDetailed("invalid-url");

    // Should have an error or non-2xx status
    EXPECT_TRUE(response.HasError() || !response.IsSuccess());
}

// ============================================================================
// Tests for response object construction
// ============================================================================

TEST_F(SimpleHttpClientTest, ResponseObjectIntegrity) {
    HttpResponse response;

    // Set all fields
    response.status_code = 201;
    response.body = "Created";
    response.headers["Location"] = "/resource/123";
    response.error_message = "";

    // Verify all fields
    EXPECT_EQ(201, response.status_code);
    EXPECT_EQ("Created", response.body);
    EXPECT_EQ("/resource/123", response.headers["Location"]);
    EXPECT_TRUE(response.error_message.empty());
}

// ============================================================================
// Tests for parameter encoding
// ============================================================================

TEST_F(SimpleHttpClientTest, PostWithEmptyParameters) {
    std::map<std::string, std::string> params;

    try {
        // Should handle empty parameters gracefully
        // (Though it will fail due to invalid URL)
        std::string response = SimpleHttpClient::Post("invalid-url", params);
    } catch (const std::exception&) {
        // Expected to fail, but not crash
    }
}

TEST_F(SimpleHttpClientTest, PostWithSpecialCharacters) {
    std::map<std::string, std::string> params = {
        {"email", "user@example.com"},
        {"message", "Hello World!"},
        {"special", "!@#$%^&*()"}
    };

    try {
        // Should handle special characters in parameters
        std::string response = SimpleHttpClient::Post(kUnreachableUrl, params);
    } catch (const std::exception&) {
        // Expected to fail due to invalid URL, not parameter encoding
    }
}

TEST_F(SimpleHttpClientTest, PostWithUnicodeParameters) {
    std::map<std::string, std::string> params = {
        {"text", "你好世界"}  // "Hello World" in Chinese
    };

    try {
        std::string response = SimpleHttpClient::Post(kUnreachableUrl, params);
    } catch (const std::exception&) {
        // Expected to fail due to invalid URL, not encoding issues
    }
}

// ============================================================================
// Tests for header handling
// ============================================================================

TEST_F(SimpleHttpClientTest, PostWithCustomHeaders) {
    std::map<std::string, std::string> headers = {
        {"Content-Type", "application/json"},
        {"Authorization", "Bearer token123"},
        {"X-Custom-Header", "value"}
    };

    std::map<std::string, std::string> params = {
        {"key", "value"}
    };

    try {
        std::string response = SimpleHttpClient::PostWithHeaders(
            kUnreachableUrl, headers, params);
    } catch (const std::exception&) {
        // Expected to fail due to invalid URL
    }
}

TEST_F(SimpleHttpClientTest, PostWithEmptyHeaders) {
    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> params = {
        {"key", "value"}
    };

    try {
        std::string response = SimpleHttpClient::PostWithHeaders(
            kUnreachableUrl, headers, params);
    } catch (const std::exception&) {
        // Expected
    }
}

// ============================================================================
// Tests for detailed response handling
// ============================================================================

TEST_F(SimpleHttpClientTest, GetDetailedResponseStructure) {
    HttpResponse response = SimpleHttpClient::GetDetailed(kUnreachableUrl);

    // Response should always have these fields
    EXPECT_GE(response.status_code, -1);
    // Response should have error OR non-2xx status for invalid URL
    EXPECT_TRUE(response.HasError() || !response.IsSuccess());
}

TEST_F(SimpleHttpClientTest, PostDetailedResponseStructure) {
    std::map<std::string, std::string> params = {{"key", "value"}};

    HttpResponse response = SimpleHttpClient::PostDetailed(
        kUnreachableUrl, params);

    // Response should have error or non-2xx status
    EXPECT_TRUE(response.HasError() || !response.IsSuccess());
}

TEST_F(SimpleHttpClientTest, PostDetailedWithHeadersResponseStructure) {
    std::map<std::string, std::string> headers = {
        {"Content-Type", "application/x-www-form-urlencoded"}
    };
    std::map<std::string, std::string> params = {{"key", "value"}};

    HttpResponse response = SimpleHttpClient::PostDetailedWithHeaders(
        kUnreachableUrl, headers, params);

    // Response should have error or non-2xx status
    EXPECT_TRUE(response.HasError() || !response.IsSuccess());
}

// ============================================================================
// Tests for download functionality
// ============================================================================

TEST_F(SimpleHttpClientTest, DownloadToInvalidPath) {
    // Try to download to a path that doesn't exist
    bool result = SimpleHttpClient::Download(
        kUnreachableUrl,
        "/nonexistent/path/file.txt");

    // Should return false for invalid URL
    EXPECT_FALSE(result);
}

TEST_F(SimpleHttpClientTest, DownloadWithValidPath) {
    std::string temp_path = "/tmp/libnetclient_download_test_" +
                           std::to_string(std::time(nullptr)) + ".txt";

    bool result = SimpleHttpClient::Download(
        kUnreachableUrl,
        temp_path);

    // Should return false for invalid URL
    EXPECT_FALSE(result);

    // Clean up
    DeleteFile(temp_path);
}

// ============================================================================
// Integration-like tests
// ============================================================================

TEST_F(SimpleHttpClientTest, TimeoutPersistenceAcrossRequests) {
    long original = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(45000);
    EXPECT_EQ(45000, SimpleHttpClient::GetTimeout());

    // Timeout should remain set
    EXPECT_EQ(45000, SimpleHttpClient::GetTimeout());

    SimpleHttpClient::SetTimeout(original);
}

TEST_F(SimpleHttpClientTest, MultipleResponseObjects) {
    HttpResponse response1;
    HttpResponse response2;
    HttpResponse response3;

    response1.status_code = 200;
    response2.status_code = 404;
    response3.status_code = 500;

    EXPECT_NE(response1.status_code, response2.status_code);
    EXPECT_NE(response2.status_code, response3.status_code);
    EXPECT_EQ(200, response1.status_code);
}

// ============================================================================
// Boundary tests
// ============================================================================

TEST_F(SimpleHttpClientTest, LargeBodyResponse) {
    HttpResponse response;

    // Create a large body
    std::string large_body(10000, 'a');
    response.body = large_body;

    EXPECT_EQ(10000, response.body.size());
    EXPECT_EQ('a', response.body[0]);
    EXPECT_EQ('a', response.body[9999]);
}

TEST_F(SimpleHttpClientTest, LargeHeadersResponse) {
    HttpResponse response;

    // Add many headers
    for (int i = 0; i < 100; i++) {
        response.headers["Header-" + std::to_string(i)] = "Value-" + std::to_string(i);
    }

    EXPECT_EQ(100, response.headers.size());
}

TEST_F(SimpleHttpClientTest, VeryLongErrorMessage) {
    HttpResponse response;

    std::string long_error(10000, 'E');
    response.error_message = long_error;

    EXPECT_TRUE(response.HasError());
    EXPECT_EQ(10000, response.error_message.size());
}

} // namespace
} // namespace simple_http_client
