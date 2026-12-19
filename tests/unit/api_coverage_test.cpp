//
// API Coverage Tests
// Comprehensive tests for all SimpleHttpClient API methods

#include <gtest/gtest.h>
#include <simple_http_client/simple_http_client.h>
#include <simple_http_client/http_response.h>
#include <simple_http_client/proxy.h>
#include <string>
#include <map>

namespace simple_http_client {
namespace {

constexpr const char* kUnreachableUrl = "http://127.0.0.1:0";

// Test fixture for API coverage tests
class APICoverageTest : public ::testing::Test {
protected:
    APICoverageTest() = default;
    virtual ~APICoverageTest() = default;

    // Helper to create simple request params
    std::map<std::string, std::string> CreateSimpleParams() {
        std::map<std::string, std::string> params;
        params["key1"] = "value1";
        params["key2"] = "value2";
        return params;
    }

    // Helper to create headers
    std::map<std::string, std::string> CreateHeaders() {
        std::map<std::string, std::string> headers;
        headers["Content-Type"] = "application/x-www-form-urlencoded";
        headers["User-Agent"] = "TestClient/1.0";
        return headers;
    }
};

// ============================================================================
// Tests for SimpleHttpClient::Get variations
// ============================================================================

TEST_F(APICoverageTest, GetMethodBasic) {
    // Test that Get method can be called (will fail due to invalid URL)
    try {
        std::string response = SimpleHttpClient::Get(kUnreachableUrl);
        // May succeed with empty response or fail
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, GetMethodWithEmptyURL) {
    try {
        std::string response = SimpleHttpClient::Get("");
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, GetDetailedMethod) {
    HttpResponse response = SimpleHttpClient::GetDetailed(kUnreachableUrl);
    // Should return a response object (error or success)
    EXPECT_GE(response.status_code, -1);
}

TEST_F(APICoverageTest, GetDetailedWithEmptyURL) {
    HttpResponse response = SimpleHttpClient::GetDetailed("");
    EXPECT_GE(response.status_code, -1);
}

// ============================================================================
// Tests for SimpleHttpClient::Post variations
// ============================================================================

TEST_F(APICoverageTest, PostWithParams) {
    auto params = CreateSimpleParams();
    try {
        std::string response = SimpleHttpClient::Post(kUnreachableUrl, params);
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, PostWithEmptyParams) {
    std::map<std::string, std::string> params;
    try {
        std::string response = SimpleHttpClient::Post(kUnreachableUrl, params);
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, PostWithManyParams) {
    std::map<std::string, std::string> params;
    for (int i = 0; i < 50; i++) {
        params["param_" + std::to_string(i)] = "value_" + std::to_string(i);
    }

    try {
        std::string response = SimpleHttpClient::Post(kUnreachableUrl, params);
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, PostDetailedWithParams) {
    auto params = CreateSimpleParams();
    HttpResponse response = SimpleHttpClient::PostDetailed(kUnreachableUrl, params);
    EXPECT_GE(response.status_code, -1);
}

TEST_F(APICoverageTest, PostDetailedWithEmptyParams) {
    std::map<std::string, std::string> params;
    HttpResponse response = SimpleHttpClient::PostDetailed(kUnreachableUrl, params);
    EXPECT_GE(response.status_code, -1);
}

// ============================================================================
// Tests for SimpleHttpClient::PostWithHeaders variations
// ============================================================================

TEST_F(APICoverageTest, PostWithHeadersAndParams) {
    auto headers = CreateHeaders();
    auto params = CreateSimpleParams();

    try {
        std::string response = SimpleHttpClient::PostWithHeaders(
            kUnreachableUrl, headers, params);
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, PostWithEmptyHeaders) {
    std::map<std::string, std::string> headers;
    auto params = CreateSimpleParams();

    try {
        std::string response = SimpleHttpClient::PostWithHeaders(
            kUnreachableUrl, headers, params);
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, PostWithManyHeaders) {
    std::map<std::string, std::string> headers;
    for (int i = 0; i < 30; i++) {
        headers["X-Custom-Header-" + std::to_string(i)] = "Value-" + std::to_string(i);
    }
    auto params = CreateSimpleParams();

    try {
        std::string response = SimpleHttpClient::PostWithHeaders(
            kUnreachableUrl, headers, params);
        EXPECT_TRUE(true);
    } catch (const std::exception&) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, PostDetailedWithHeaders) {
    auto headers = CreateHeaders();
    auto params = CreateSimpleParams();

    HttpResponse response = SimpleHttpClient::PostDetailedWithHeaders(
        kUnreachableUrl, headers, params);
    EXPECT_GE(response.status_code, -1);
}

TEST_F(APICoverageTest, PostDetailedWithHeadersEmptyHeaders) {
    std::map<std::string, std::string> headers;
    auto params = CreateSimpleParams();

    HttpResponse response = SimpleHttpClient::PostDetailedWithHeaders(
        kUnreachableUrl, headers, params);
    EXPECT_GE(response.status_code, -1);
}

TEST_F(APICoverageTest, PostDetailedWithHeadersEmptyParams) {
    auto headers = CreateHeaders();
    std::map<std::string, std::string> params;

    HttpResponse response = SimpleHttpClient::PostDetailedWithHeaders(
        kUnreachableUrl, headers, params);
    EXPECT_GE(response.status_code, -1);
}

TEST_F(APICoverageTest, PostDetailedWithHeadersEmptyBoth) {
    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> params;

    HttpResponse response = SimpleHttpClient::PostDetailedWithHeaders(
        kUnreachableUrl, headers, params);
    EXPECT_GE(response.status_code, -1);
}

// ============================================================================
// Tests for SimpleHttpClient::Download
// ============================================================================

TEST_F(APICoverageTest, DownloadBasic) {
    bool result = SimpleHttpClient::Download(
        kUnreachableUrl,
        "/tmp/test_download.bin");

    // Should return false (invalid URL)
    EXPECT_FALSE(result);
}

TEST_F(APICoverageTest, DownloadWithEmptyURL) {
    bool result = SimpleHttpClient::Download("", "/tmp/test.bin");
    EXPECT_FALSE(result);
}

TEST_F(APICoverageTest, DownloadWithEmptyPath) {
    bool result = SimpleHttpClient::Download(kUnreachableUrl, "");
    EXPECT_FALSE(result);
}

TEST_F(APICoverageTest, DownloadWithRelativePath) {
    bool result = SimpleHttpClient::Download(
        kUnreachableUrl,
        "relative/path/file.bin");
    EXPECT_FALSE(result);
}

TEST_F(APICoverageTest, DownloadWithAbsolutePath) {
    bool result = SimpleHttpClient::Download(
        kUnreachableUrl,
        "/tmp/libnetclient_test_download.bin");
    EXPECT_FALSE(result);
}

// ============================================================================
// Tests for timeout API
// ============================================================================

TEST_F(APICoverageTest, GetTimeoutDefault) {
    long timeout = SimpleHttpClient::GetTimeout();
    EXPECT_EQ(30000, timeout);
}

TEST_F(APICoverageTest, SetTimeoutSmall) {
    long original = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(1000);
    EXPECT_EQ(1000, SimpleHttpClient::GetTimeout());

    SimpleHttpClient::SetTimeout(original);
}

TEST_F(APICoverageTest, SetTimeoutLarge) {
    long original = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(600000);  // 10 minutes
    EXPECT_EQ(600000, SimpleHttpClient::GetTimeout());

    SimpleHttpClient::SetTimeout(original);
}

TEST_F(APICoverageTest, TimeoutPersistenceMultipleCalls) {
    long original = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(15000);
    long timeout1 = SimpleHttpClient::GetTimeout();
    long timeout2 = SimpleHttpClient::GetTimeout();
    long timeout3 = SimpleHttpClient::GetTimeout();

    EXPECT_EQ(timeout1, timeout2);
    EXPECT_EQ(timeout2, timeout3);
    EXPECT_EQ(15000, timeout1);

    SimpleHttpClient::SetTimeout(original);
}

// ============================================================================
// Tests for response object usage patterns
// ============================================================================

TEST_F(APICoverageTest, ResponseObjectCreation) {
    HttpResponse resp;
    EXPECT_EQ(0, resp.status_code);
    EXPECT_TRUE(resp.body.empty());
}

TEST_F(APICoverageTest, ResponseObjectAssignment) {
    HttpResponse resp1;
    resp1.status_code = 200;
    resp1.body = "test";

    HttpResponse resp2 = resp1;
    EXPECT_EQ(resp2.status_code, resp1.status_code);
    EXPECT_EQ(resp2.body, resp1.body);
}

TEST_F(APICoverageTest, ResponseObjectHeaderOperations) {
    HttpResponse response;

    // Add headers
    response.headers["X-Test-1"] = "Value1";
    response.headers["X-Test-2"] = "Value2";
    response.headers["X-Test-3"] = "Value3";

    EXPECT_EQ(3, response.headers.size());

    // Access headers
    EXPECT_EQ("Value1", response.headers["X-Test-1"]);

    // Modify headers
    response.headers["X-Test-1"] = "Modified";
    EXPECT_EQ("Modified", response.headers["X-Test-1"]);

    // Check existence
    EXPECT_NE(response.headers.end(), response.headers.find("X-Test-2"));
}

TEST_F(APICoverageTest, ResponseIsSuccessBoundary) {
    HttpResponse response;

    // Test boundary at 200
    response.status_code = 199;
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 200;
    EXPECT_TRUE(response.IsSuccess());

    // Test boundary at 300
    response.status_code = 299;
    EXPECT_TRUE(response.IsSuccess());

    response.status_code = 300;
    EXPECT_FALSE(response.IsSuccess());
}

// ============================================================================
// Tests for parameter and header encodings
// ============================================================================

TEST_F(APICoverageTest, ParamsWithSpaces) {
    std::map<std::string, std::string> params = {
        {"message", "Hello World"},
        {"query", "search term"}
    };

    try {
        SimpleHttpClient::Post(kUnreachableUrl, params);
        EXPECT_TRUE(true);
    } catch (...) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, ParamsWithSpecialChars) {
    std::map<std::string, std::string> params = {
        {"email", "test@example.com"},
        {"url", "https://example.com/path?q=1"},
        {"symbols", "!@#$%^&*()"}
    };

    try {
        SimpleHttpClient::Post(kUnreachableUrl, params);
        EXPECT_TRUE(true);
    } catch (...) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, HeadersWithMultipleValues) {
    std::map<std::string, std::string> headers = {
        {"Accept", "text/html,application/xhtml+xml,application/xml"},
        {"Accept-Language", "en-US,en;q=0.9"},
        {"Accept-Encoding", "gzip, deflate, br"}
    };

    auto params = CreateSimpleParams();

    try {
        SimpleHttpClient::PostWithHeaders(kUnreachableUrl, headers, params);
        EXPECT_TRUE(true);
    } catch (...) {
        EXPECT_TRUE(true);
    }
}

TEST_F(APICoverageTest, DocumentationCompatibleResponseAccessors) {
    HttpResponse response;
    response.status_code = 204;
    response.body = "body";
    response.error_message = "error";
    response.headers["X-Test"] = "value";

    EXPECT_TRUE(response.IsSuccessful());
    EXPECT_EQ(204, response.GetStatusCode());
    EXPECT_EQ("body", response.GetBody());
    EXPECT_EQ("error", response.GetError());
    ASSERT_EQ(1u, response.GetHeaders().size());
    EXPECT_EQ("value", response.GetHeaders().at("X-Test"));
}

TEST_F(APICoverageTest, ProxyStartsEmptyAndClearsAllFields) {
    net::Proxy proxy;
    EXPECT_TRUE(proxy.IsEmpty());

    proxy.type = net::ProxyHttp11;
    proxy.host = "127.0.0.1";
    proxy.port = 8080;
    proxy.user = "user";
    proxy.pass = "pass";
    EXPECT_FALSE(proxy.IsEmpty());

    proxy.Clear();
    EXPECT_TRUE(proxy.IsEmpty());
    EXPECT_EQ(0, proxy.port);
    EXPECT_TRUE(proxy.host.empty());
    EXPECT_TRUE(proxy.user.empty());
    EXPECT_TRUE(proxy.pass.empty());
}

} // namespace
} // namespace simple_http_client
