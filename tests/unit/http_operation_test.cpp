#include <gtest/gtest.h>

#include "http_operation.h"
#include "http_callback_dispatcher.h"
#include "http_trans_thread.h"
#include <simple_http_client/curl_http_request.h>

#include <curl/curl.h>

#include <future>
#include <memory>
#include <stdexcept>
#include <string>

namespace simple_http_client {
namespace {

class OperationRequest : public net::CurlHttpRequest {
public:
    OperationRequest()
        : CurlHttpRequest("http://127.0.0.1:0", ContentCallback()) {}

    void SetStatus(int status) { response_code_ = status; }
    void SetResponseHead(const std::string& head) { rsp_head_ = head; }
    void SetResult(CURLcode result) { result_ = result; }
};

struct TransThreadGuard {
    TransThreadGuard() { net::HttpTransThread::GetInstance().Start(); }
    ~TransThreadGuard() { net::HttpTransThread::GetInstance().Stop(); }
};

TEST(HttpOperationTest, ParsesHeadersAndTrimsNamesAndValues) {
    const auto headers = ParseRawResponseHeaders(
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json\r\n"
        "X-Empty:\r\n"
        "Malformed-Line\r\n"
        ": empty-name\r\n"
        " X-Trim :  value \t\r\n"
        "X-Duplicate: first\r\n"
        "X-Duplicate: second\r\n");

    ASSERT_EQ(4u, headers.size());
    EXPECT_EQ("application/json", headers.at("Content-Type"));
    EXPECT_EQ("", headers.at("X-Empty"));
    EXPECT_EQ("value", headers.at("X-Trim"));
    EXPECT_EQ("second", headers.at("X-Duplicate"));
}

TEST(HttpOperationTest, NewStatusLineClearsRedirectHeaders) {
    const auto headers = ParseRawResponseHeaders(
        "HTTP/1.1 302 Found\r\n"
        "X-Old: old\r\n"
        "Location: /next\r\n"
        "\r\n"
        "HTTP/1.1 200 OK\r\n"
        "X-Final: final\r\n");

    ASSERT_EQ(1u, headers.size());
    EXPECT_EQ("final", headers.at("X-Final"));
    EXPECT_EQ(headers.end(), headers.find("X-Old"));
    EXPECT_EQ(headers.end(), headers.find("Location"));
}

TEST(HttpOperationTest, EncodesFormRequestBody) {
    EXPECT_EQ("", EncodeFormRequestBody({}));

    const std::map<std::string, std::string> params{
        {"b", "hello world"},
        {"a", "x&y"},
    };
    EXPECT_EQ("a=x%26y&b=hello%20world", EncodeFormRequestBody(params));

    const auto unicode = EncodeFormRequestBody({{"name", "你好"}});
    EXPECT_NE(std::string::npos, unicode.find("name="));
    EXPECT_NE(std::string::npos, unicode.find("%"));
}

TEST(HttpOperationTest, CompleteIgnoresNullState) {
    CompleteHttpOperation(nullptr, nullptr, true, 200);
}

TEST(HttpOperationTest, CompleteUsesContentAndFallbackStatus) {
    auto state = std::make_shared<HttpOperationState>();
    auto content = std::make_shared<std::string>("response-body");

    CompleteHttpOperation(state, content, true, 201);

    EXPECT_TRUE(state->completed);
    EXPECT_EQ(201, state->response.status_code);
    EXPECT_EQ("response-body", state->response.body);
    EXPECT_FALSE(state->response.HasError());
}

TEST(HttpOperationTest, CompleteNormalizesInvalidStatusAndParsesHeaders) {
    auto request = std::make_shared<OperationRequest>();
    request->SetStatus(99);
    request->SetResponseHead(
        "HTTP/1.1 200 OK\r\nX-Test: value\r\n");

    auto state = std::make_shared<HttpOperationState>();
    state->request = request;
    CompleteHttpOperation(state, nullptr, true, 0);

    EXPECT_EQ(0, state->response.status_code);
    ASSERT_EQ(1u, state->response.headers.size());
    EXPECT_EQ("value", state->response.headers.at("X-Test"));
}

TEST(HttpOperationTest, CompleteMapsCurlFailures) {
    auto request = std::make_shared<OperationRequest>();
    request->SetResult(CURLE_OK);
    auto state = std::make_shared<HttpOperationState>();
    state->request = request;

    CompleteHttpOperation(
        state, nullptr, false, CURLE_COULDNT_CONNECT);

    EXPECT_EQ(curl_easy_strerror(CURLE_COULDNT_CONNECT),
              state->response.error_message);

    auto dns_request = std::make_shared<OperationRequest>();
    dns_request->SetResult(CURLE_COULDNT_RESOLVE_HOST);
    auto dns_state = std::make_shared<HttpOperationState>();
    dns_state->request = dns_request;
    CompleteHttpOperation(dns_state, nullptr, false, 0);
    EXPECT_EQ(curl_easy_strerror(CURLE_COULDNT_RESOLVE_HOST),
              dns_state->response.error_message);

    auto generic_state = std::make_shared<HttpOperationState>();
    CompleteHttpOperation(generic_state, nullptr, false, 99999);
    EXPECT_EQ("HTTP request failed", generic_state->response.error_message);
}

TEST(HttpOperationTest, CompletionIsIdempotent) {
    auto state = std::make_shared<HttpOperationState>();
    auto first = std::make_shared<std::string>("first");
    auto second = std::make_shared<std::string>("second");

    CompleteHttpOperation(state, first, true, 200);
    CompleteHttpOperation(state, second, true, 500);

    EXPECT_EQ(200, state->response.status_code);
    EXPECT_EQ("first", state->response.body);
}

TEST(HttpOperationTest, CompletionWithoutDispatcherDropsOnlyCallback) {
    auto state = std::make_shared<HttpOperationState>();
    bool called = false;
    state->callback = [&called](const HttpResponse&) { called = true; };

    CompleteHttpOperation(state, nullptr, true, 200);
    EXPECT_TRUE(state->completed);
    EXPECT_FALSE(called);
}

TEST(HttpOperationTest, CompletionPostsCallbackAndContainsExceptions) {
    TransThreadGuard transport;
    auto dispatcher =
        net::HttpTransThread::GetInstance().callback_dispatcher();
    ASSERT_NE(nullptr, dispatcher);

    auto state = std::make_shared<HttpOperationState>();
    auto done = std::make_shared<std::promise<HttpResponse>>();
    auto future = done->get_future();
    state->callback = [done](const HttpResponse& response) {
        done->set_value(response);
        throw std::runtime_error("user callback failure");
    };

    CompleteHttpOperation(
        state, std::make_shared<std::string>("async"), true, 200);
    ASSERT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    EXPECT_EQ("async", future.get().body);

    auto follow_up = std::make_shared<std::promise<void>>();
    auto follow_future = follow_up->get_future();
    dispatcher->Post([follow_up]() { follow_up->set_value(); });
    EXPECT_EQ(std::future_status::ready,
              follow_future.wait_for(std::chrono::seconds(5)));
}

}  // namespace
}  // namespace simple_http_client
