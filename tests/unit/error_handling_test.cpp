//
// Error Handling Tests
// Comprehensive tests for error conditions and edge cases

#include <gtest/gtest.h>
#include <simple_http_client/simple_http_client.h>
#include <simple_http_client/http_response.h>
#include <simple_http_client/net_errors.h>
#include <string>
#include <map>
#include <climits>

namespace simple_http_client {
namespace {

// Test fixture for error handling tests
class ErrorHandlingTest : public ::testing::Test {
protected:
    ErrorHandlingTest() = default;
    virtual ~ErrorHandlingTest() = default;
};

// ============================================================================
// Tests for HTTP status codes
// ============================================================================

TEST_F(ErrorHandlingTest, StatusCode1xx) {
    // 1xx are informational, not success
    HttpResponse response;
    response.status_code = 100;
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 101;
    EXPECT_FALSE(response.IsSuccess());
}

TEST_F(ErrorHandlingTest, StatusCode2xx) {
    // 2xx are success codes
    HttpResponse response;

    for (int code = 200; code <= 299; code++) {
        response.status_code = code;
        EXPECT_TRUE(response.IsSuccess()) << "Status code " << code << " should be success";
    }
}

TEST_F(ErrorHandlingTest, StatusCode3xx) {
    // 3xx are redirects, not success
    HttpResponse response;

    for (int code = 300; code <= 399; code++) {
        response.status_code = code;
        EXPECT_FALSE(response.IsSuccess()) << "Status code " << code << " should not be success";
    }
}

TEST_F(ErrorHandlingTest, StatusCode4xx) {
    // 4xx are client errors, not success
    HttpResponse response;

    response.status_code = 400;  // Bad Request
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 401;  // Unauthorized
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 403;  // Forbidden
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 404;  // Not Found
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 409;  // Conflict
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 429;  // Too Many Requests
    EXPECT_FALSE(response.IsSuccess());
}

TEST_F(ErrorHandlingTest, StatusCode5xx) {
    // 5xx are server errors, not success
    HttpResponse response;

    response.status_code = 500;  // Internal Server Error
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 502;  // Bad Gateway
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 503;  // Service Unavailable
    EXPECT_FALSE(response.IsSuccess());

    response.status_code = 504;  // Gateway Timeout
    EXPECT_FALSE(response.IsSuccess());
}

TEST_F(ErrorHandlingTest, ZeroStatusCode) {
    // Zero status code indicates no response received
    HttpResponse response;
    response.status_code = 0;
    EXPECT_FALSE(response.IsSuccess());
}

TEST_F(ErrorHandlingTest, NegativeStatusCode) {
    // Negative status codes should not be success
    HttpResponse response;
    response.status_code = -1;
    EXPECT_FALSE(response.IsSuccess());
}

// ============================================================================
// Tests for error messages
// ============================================================================

TEST_F(ErrorHandlingTest, EmptyErrorMessage) {
    HttpResponse response;
    response.error_message = "";
    EXPECT_FALSE(response.HasError());
}

TEST_F(ErrorHandlingTest, SingleCharErrorMessage) {
    HttpResponse response;
    response.error_message = "E";
    EXPECT_TRUE(response.HasError());
}

TEST_F(ErrorHandlingTest, LongErrorMessage) {
    HttpResponse response;
    std::string long_error(1000, 'E');
    response.error_message = long_error;
    EXPECT_TRUE(response.HasError());
    EXPECT_EQ(1000, response.error_message.size());
}

TEST_F(ErrorHandlingTest, MultilineErrorMessage) {
    HttpResponse response;
    response.error_message = "Line 1\nLine 2\nLine 3";
    EXPECT_TRUE(response.HasError());
    EXPECT_NE(std::string::npos, response.error_message.find('\n'));
}

TEST_F(ErrorHandlingTest, SpecialCharactersInErrorMessage) {
    HttpResponse response;
    response.error_message = "Error: !@#$%^&*() \t\n\r";
    EXPECT_TRUE(response.HasError());
}

// ============================================================================
// Tests for error state combinations
// ============================================================================

TEST_F(ErrorHandlingTest, SuccessStatusWithErrorMessage) {
    // Contradictory state: success status but error message present
    HttpResponse response;
    response.status_code = 200;
    response.error_message = "Unexpected error";

    EXPECT_TRUE(response.IsSuccess());
    EXPECT_TRUE(response.HasError());
}

TEST_F(ErrorHandlingTest, ErrorStatusWithoutErrorMessage) {
    // Error status but no error message
    HttpResponse response;
    response.status_code = 500;
    response.error_message = "";

    EXPECT_FALSE(response.IsSuccess());
    EXPECT_FALSE(response.HasError());
}

TEST_F(ErrorHandlingTest, SuccessStatusWithoutErrorMessage) {
    // Correct state: success status and no error message
    HttpResponse response;
    response.status_code = 200;
    response.error_message = "";

    EXPECT_TRUE(response.IsSuccess());
    EXPECT_FALSE(response.HasError());
}

TEST_F(ErrorHandlingTest, ErrorStatusWithErrorMessage) {
    // Correct state: error status and error message
    HttpResponse response;
    response.status_code = 500;
    response.error_message = "Server error";

    EXPECT_FALSE(response.IsSuccess());
    EXPECT_TRUE(response.HasError());
}

// ============================================================================
// Tests for response body with errors
// ============================================================================

TEST_F(ErrorHandlingTest, ErrorResponseWithEmptyBody) {
    HttpResponse response;
    response.status_code = 404;
    response.body = "";
    response.error_message = "Not Found";

    EXPECT_FALSE(response.IsSuccess());
    EXPECT_TRUE(response.HasError());
    EXPECT_TRUE(response.body.empty());
}

TEST_F(ErrorHandlingTest, ErrorResponseWithErrorBody) {
    HttpResponse response;
    response.status_code = 400;
    response.body = "{\"error\": \"Invalid request\"}";
    response.error_message = "Bad Request";

    EXPECT_FALSE(response.IsSuccess());
    EXPECT_TRUE(response.HasError());
    EXPECT_FALSE(response.body.empty());
}

TEST_F(ErrorHandlingTest, SuccessResponseWithLargeBody) {
    HttpResponse response;
    response.status_code = 200;
    response.body = std::string(50000, 'x');
    response.error_message = "";

    EXPECT_TRUE(response.IsSuccess());
    EXPECT_FALSE(response.HasError());
    EXPECT_EQ(50000, response.body.size());
}

// ============================================================================
// Tests for timeout edge cases
// ============================================================================

TEST_F(ErrorHandlingTest, TimeoutBoundaryValues) {
    long original = SimpleHttpClient::GetTimeout();

    // Test minimum
    SimpleHttpClient::SetTimeout(1);
    EXPECT_EQ(1, SimpleHttpClient::GetTimeout());

    // Test typical values
    SimpleHttpClient::SetTimeout(5000);
    EXPECT_EQ(5000, SimpleHttpClient::GetTimeout());

    // Test large values
    SimpleHttpClient::SetTimeout(300000);  // 5 minutes
    EXPECT_EQ(300000, SimpleHttpClient::GetTimeout());

    SimpleHttpClient::SetTimeout(original);
}

TEST_F(ErrorHandlingTest, ZeroTimeout) {
    long original = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(0);
    EXPECT_EQ(0, SimpleHttpClient::GetTimeout());

    SimpleHttpClient::SetTimeout(original);
}

TEST_F(ErrorHandlingTest, MaxTimeoutValue) {
    long original = SimpleHttpClient::GetTimeout();

    SimpleHttpClient::SetTimeout(LONG_MAX);
    EXPECT_EQ(LONG_MAX, SimpleHttpClient::GetTimeout());

    SimpleHttpClient::SetTimeout(original);
}

// ============================================================================
// Tests for response to string with error states
// ============================================================================

TEST_F(ErrorHandlingTest, ToStringWith200Status) {
    HttpResponse response;
    response.status_code = 200;
    response.body = "Success";

    std::string str = response.ToString();
    EXPECT_NE(std::string::npos, str.find("200"));
    // Body may or may not appear in ToString() output
    EXPECT_FALSE(str.empty());
}

TEST_F(ErrorHandlingTest, ToStringWith404Status) {
    HttpResponse response;
    response.status_code = 404;
    response.error_message = "Not Found";

    std::string str = response.ToString();
    EXPECT_NE(std::string::npos, str.find("404"));
}

TEST_F(ErrorHandlingTest, ToStringWith500Status) {
    HttpResponse response;
    response.status_code = 500;
    response.error_message = "Internal Server Error";

    std::string str = response.ToString();
    EXPECT_NE(std::string::npos, str.find("500"));
}

TEST_F(ErrorHandlingTest, ToStringWithComplexResponse) {
    HttpResponse response;
    response.status_code = 201;
    response.body = "Created resource";
    response.headers["Location"] = "/resource/123";
    response.headers["Content-Type"] = "application/json";
    response.error_message = "";

    std::string str = response.ToString();
    EXPECT_FALSE(str.empty());
    EXPECT_NE(std::string::npos, str.find("201"));
}

// ============================================================================
// Tests for headers in error responses
// ============================================================================

TEST_F(ErrorHandlingTest, ErrorResponseWithRetryAfterHeader) {
    HttpResponse response;
    response.status_code = 429;  // Too Many Requests
    response.headers["Retry-After"] = "3600";
    response.error_message = "Rate limited";

    EXPECT_FALSE(response.IsSuccess());
    EXPECT_TRUE(response.HasError());
    EXPECT_EQ("3600", response.headers["Retry-After"]);
}

TEST_F(ErrorHandlingTest, ErrorResponseWithWWWAuthenticateHeader) {
    HttpResponse response;
    response.status_code = 401;  // Unauthorized
    response.headers["WWW-Authenticate"] = "Bearer realm=\"api\"";
    response.error_message = "Unauthorized";

    EXPECT_FALSE(response.IsSuccess());
    EXPECT_TRUE(response.HasError());
    EXPECT_FALSE(response.headers["WWW-Authenticate"].empty());
}

TEST_F(ErrorHandlingTest, ErrorResponseWithMultipleHeaders) {
    HttpResponse response;
    response.status_code = 400;

    response.headers["Content-Type"] = "application/json";
    response.headers["Content-Length"] = "123";
    response.headers["X-Error-Code"] = "INVALID_REQUEST";
    response.headers["X-Request-ID"] = "req-12345";

    EXPECT_EQ(4, response.headers.size());
    EXPECT_FALSE(response.IsSuccess());
}

} // namespace
} // namespace simple_http_client
