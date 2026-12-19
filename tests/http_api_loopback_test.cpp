#include <gtest/gtest.h>

#include "http_request_sync.h"
#include "http_trans_thread.h"
#include "test_http_server.h"

#include <simple_http_client/simple_http_client.h>

#include <chrono>
#include <climits>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

using simple_http_client::AsyncCallback;
using simple_http_client::HttpResponse;
using simple_http_client::SimpleHttpClient;
using test_support::TestHttpServer;

class HttpApiLoopbackTest : public ::testing::Test {
protected:
    void SetUp() override {
        old_timeout_ = SimpleHttpClient::GetTimeout();
        old_ca_bundle_ = SimpleHttpClient::GetCaBundleFile();
        SimpleHttpClient::SetTimeout(5000);

        InstallDefaultRoutes(server_);
        ASSERT_TRUE(server_.Start());
    }

    void TearDown() override {
        net::HttpTransThread::GetInstance().Stop();
        server_.Stop();
        SimpleHttpClient::SetTimeout(old_timeout_);
        SimpleHttpClient::SetCaBundleFile(old_ca_bundle_);
    }

    template <typename Start>
    HttpResponse WaitForAsync(Start start) {
        auto promise = std::make_shared<std::promise<HttpResponse>>();
        auto future = promise->get_future();
        start([promise](const HttpResponse& response) {
            try {
                promise->set_value(response);
            } catch (...) {
            }
        });

        if (future.wait_for(std::chrono::seconds(10)) !=
            std::future_status::ready) {
            ADD_FAILURE() << "async request did not complete";
            return {};
        }
        return future.get();
    }

    TestHttpServer server_;
    long old_timeout_ = 30000;
    std::string old_ca_bundle_;
};

TEST_F(HttpApiLoopbackTest, DetailedAndStringApisPerformGetAndPost) {
    const std::map<std::string, std::string> headers{
        {"X-Custom-Header", "header-value"}};
    const std::map<std::string, std::string> params{
        {"name", "test"}, {"message", "hello world"}};

    auto get = SimpleHttpClient::GetDetailed(server_.url("/ok"));
    EXPECT_EQ(200, get.status_code);
    EXPECT_EQ("hello-world", get.body);
    EXPECT_TRUE(get.error_message.empty());

    EXPECT_EQ("hello-world", SimpleHttpClient::Get(server_.url("/ok")));
    EXPECT_EQ("header-value", SimpleHttpClient::GetWithHeaders(
        server_.url("/echo-header"), headers));

    auto post = SimpleHttpClient::PostDetailed(server_.url("/post"), params);
    EXPECT_EQ(200, post.status_code);
    EXPECT_NE(std::string::npos, post.body.find("message=hello%20world"));

    auto post_with_headers = SimpleHttpClient::PostDetailedWithHeaders(
        server_.url("/post"), headers, params);
    EXPECT_EQ(200, post_with_headers.status_code);
    ASSERT_EQ(1u, post_with_headers.headers.count("X-Request-Header"));
    EXPECT_EQ("header-value",
              post_with_headers.headers.at("X-Request-Header"));

    EXPECT_FALSE(SimpleHttpClient::Post(server_.url("/post"), params).empty());
    EXPECT_FALSE(SimpleHttpClient::PostWithHeaders(
        server_.url("/post"), headers, params).empty());
}

TEST_F(HttpApiLoopbackTest, ThrowingApisReportHttpAndTransportFailures) {
    EXPECT_THROW(SimpleHttpClient::Get(server_.url("/status")),
                 std::runtime_error);
    EXPECT_THROW(SimpleHttpClient::Post(
                     server_.url("/status"), {{"key", "value"}}),
                 std::runtime_error);
    EXPECT_THROW(SimpleHttpClient::Get("http://127.0.0.1:0"),
                 std::runtime_error);

    auto closed = SimpleHttpClient::GetDetailed(server_.url("/close"));
    EXPECT_TRUE(closed.HasError());
    EXPECT_FALSE(closed.IsSuccess());
}

TEST_F(HttpApiLoopbackTest, RedirectKeepsOnlyFinalResponseHeaders) {
    server_.On("/redirect-with-old-header", [](const test_support::HttpRequest&) {
        auto response = test_support::HttpResponse::Redirect("/ok");
        response.headers["X-Old"] = "old-value";
        return response;
    });

    auto response = SimpleHttpClient::GetDetailed(
        server_.url("/redirect-with-old-header"));
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ("hello-world", response.body);
    EXPECT_EQ(0u, response.headers.count("X-Old"));
    EXPECT_EQ(1u, response.headers.count("X-Test"));
}

TEST_F(HttpApiLoopbackTest, DownloadRejectsHttpAndFilesystemFailures) {
    EXPECT_FALSE(SimpleHttpClient::Download(
        server_.url("/status"), "unused.bin"));

    const auto invalid_path = std::filesystem::temp_directory_path() /
        "simple_http_client_missing_directory_for_api_test" / "file.bin";
    EXPECT_FALSE(SimpleHttpClient::Download(
        server_.url("/ok"), invalid_path.string()));
}

TEST_F(HttpApiLoopbackTest, AllAsyncWrappersComplete) {
    const std::map<std::string, std::string> headers{
        {"X-Custom-Header", "async-header"}};
    const std::map<std::string, std::string> params{
        {"async", "yes"}, {"message", "hello world"}};
    const auto ok = server_.url("/ok");
    const auto echo = server_.url("/echo-header");
    const auto post = server_.url("/post");

    EXPECT_EQ(200, WaitForAsync([&](AsyncCallback callback) {
        SimpleHttpClient::GetAsync(ok, callback);
    }).status_code);

    auto get_with_headers = WaitForAsync([&](AsyncCallback callback) {
        SimpleHttpClient::GetAsyncWithHeaders(echo, headers, callback);
    });
    EXPECT_EQ(200, get_with_headers.status_code);
    EXPECT_EQ("async-header", get_with_headers.body);

    auto post_async = WaitForAsync([&](AsyncCallback callback) {
        SimpleHttpClient::PostAsync(post, params, callback);
    });
    EXPECT_EQ(200, post_async.status_code);
    EXPECT_NE(std::string::npos, post_async.body.find("async=yes"));

    auto post_with_headers = WaitForAsync([&](AsyncCallback callback) {
        SimpleHttpClient::PostAsyncWithHeaders(
            post, headers, params, callback);
    });
    EXPECT_EQ(200, post_with_headers.status_code);
    EXPECT_EQ(1u, post_with_headers.headers.count("X-Request-Header"));

    EXPECT_EQ(200, WaitForAsync([&](AsyncCallback callback) {
        SimpleHttpClient::GetAsyncDetailed(ok, callback);
    }).status_code);

    EXPECT_EQ(200, WaitForAsync([&](AsyncCallback callback) {
        SimpleHttpClient::PostAsyncDetailed(post, params, callback);
    }).status_code);

    EXPECT_EQ(200, WaitForAsync([&](AsyncCallback callback) {
        SimpleHttpClient::PostAsyncDetailedWithHeaders(
            post, headers, params, callback);
    }).status_code);

    SimpleHttpClient::GetAsync(ok, {});
}

TEST_F(HttpApiLoopbackTest, HttpRequestSyncSupportsHeadersPostAndErrors) {
    simple_http_client::HttpRequestSync request;
    const std::map<std::string, std::string> headers{
        {"X-Custom-Header", "sync-header"}};

    auto get = request.Execute(
        server_.url("/echo-header"), &headers, nullptr, false);
    EXPECT_TRUE(get.completed);
    EXPECT_EQ(200, get.status_code);
    EXPECT_EQ("sync-header", get.body);

    const std::map<std::string, std::string> params{{"sync", "post"}};
    auto post = request.Execute(
        server_.url("/post"), nullptr, &params, true);
    EXPECT_TRUE(post.completed);
    EXPECT_EQ(200, post.status_code);
    EXPECT_NE(std::string::npos, post.body.find("sync=post"));

    auto missing = request.Execute(server_.url("/status"));
    EXPECT_TRUE(missing.completed);
    EXPECT_EQ(404, missing.status_code);
}

TEST_F(HttpApiLoopbackTest, SyncRequestClampsHugeTimeoutWait) {
    SimpleHttpClient::SetTimeout(LONG_MAX);
    simple_http_client::HttpRequestSync request;
    auto response = request.Execute("http://127.0.0.1:0");
    EXPECT_TRUE(response.completed);
    EXPECT_FALSE(response.error_message.empty());
}

TEST_F(HttpApiLoopbackTest, CaBundleAccessorRoundTrips) {
    SimpleHttpClient::SetCaBundleFile("test-ca.pem");
    EXPECT_EQ("test-ca.pem", SimpleHttpClient::GetCaBundleFile());
    SimpleHttpClient::SetCaBundleFile("");
    EXPECT_TRUE(SimpleHttpClient::GetCaBundleFile().empty());
}

}  // namespace
