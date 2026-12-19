#include <gtest/gtest.h>

#include "http_task_runner.h"
#include "test_http_server.h"

#include <simple_http_client/curl_http_request.h>
#include <simple_http_client/curl_network_session_manager_uv.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <string>
#include <tuple>

namespace net {
namespace {

using test_support::TestHttpServer;

class CurlManagerIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        InstallDefaultRoutes(server_);
        ASSERT_TRUE(server_.Start());

        runner_ = std::make_shared<HttpTaskRunner>();
        ASSERT_TRUE(runner_->Start());
        manager_ = std::make_shared<CurlNetworkSessionManager>(runner_);
        ASSERT_TRUE(manager_->Initialize());
    }

    void TearDown() override {
        if (manager_)
            manager_->Shutdown();
        if (runner_)
            runner_->StopAndJoin();
        server_.Stop();
    }

    std::shared_ptr<CurlHttpRequest> MakeRequest(
        const std::string& path,
        std::shared_ptr<std::promise<int>> completion = nullptr) {
        return std::make_shared<CurlHttpRequest>(
            server_.url(path),
            [completion](const std::shared_ptr<std::string>&,
                         bool succeeded, int code) {
                if (completion) {
                    try {
                        completion->set_value(succeeded ? code : -code);
                    } catch (...) {
                    }
                }
            });
    }

    TestHttpServer server_;
    std::shared_ptr<HttpTaskRunner> runner_;
    std::shared_ptr<CurlNetworkSessionManager> manager_;
};

TEST_F(CurlManagerIntegrationTest, InitializationAndWeakFlag) {
    EXPECT_TRUE(manager_->initialized());
    EXPECT_EQ(0, manager_->still_running());
    EXPECT_TRUE(manager_->Initialize());

    WeakCallbackFlag flag;
    EXPECT_TRUE(flag.IsValid());
    flag.Invalidate();
    EXPECT_FALSE(flag.IsValid());
}

TEST_F(CurlManagerIntegrationTest, SuccessfulAndFailedTransfersFinalize) {
    auto ok_done = std::make_shared<std::promise<int>>();
    auto ok_future = ok_done->get_future();
    auto ok_request = MakeRequest("/ok", ok_done);
    manager_->AddSession(ok_request);
    ASSERT_EQ(std::future_status::ready,
              ok_future.wait_for(std::chrono::seconds(10)));
    EXPECT_EQ(200, ok_future.get());
    manager_->RemoveSession(ok_request.get());

    auto close_done = std::make_shared<std::promise<int>>();
    auto close_future = close_done->get_future();
    auto close_request = MakeRequest("/close", close_done);
    manager_->AddSession(close_request);
    ASSERT_EQ(std::future_status::ready,
              close_future.wait_for(std::chrono::seconds(10)));
    EXPECT_NE(0, close_future.get());
}

TEST_F(CurlManagerIntegrationTest, MultipartUploadReadsFormAndFileContent) {
    const auto upload_path = std::filesystem::temp_directory_path() /
        "simple_http_client_manager_upload.txt";
    {
        std::ofstream output(upload_path, std::ios::binary | std::ios::trunc);
        output << "file-payload";
    }

    server_.On("/upload", [](const test_support::HttpRequest& request) {
        return test_support::HttpResponse::Ok(request.body);
    });

    auto done = std::make_shared<std::promise<std::tuple<bool, int, std::string>>>();
    auto future = done->get_future();
    auto content_request = std::make_shared<CurlHttpRequest>(
        server_.url("/upload"),
        [done](const std::shared_ptr<std::string>& content,
               bool succeeded, int code) {
            try {
                done->set_value({succeeded, code, content ? *content : ""});
            } catch (...) {
            }
        },
        CurlHttpRequest::ProgressCallback(),
        CurlHttpRequest::SpeedCallback(),
        CurlHttpRequest::TransferCallback(),
        true);
    ASSERT_TRUE(content_request->AddForm("field", "field-value"));
    ASSERT_TRUE(content_request->AddFormFile(
        "file", upload_path.string().c_str()));

    manager_->AddSession(content_request);
    ASSERT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(10)));
    const auto [succeeded, code, body] = future.get();
    ASSERT_TRUE(succeeded) << "completion code: " << code;
    EXPECT_EQ(200, code);
    EXPECT_NE(std::string::npos, body.find("field-value"));
    EXPECT_NE(std::string::npos, body.find("simple_http_client_manager_upload.txt"));
    EXPECT_NE(std::string::npos, body.find("file-payload"));

    std::error_code error;
    std::filesystem::remove(upload_path, error);
}

TEST_F(CurlManagerIntegrationTest, RemovesActiveAndUnknownSessions) {
    auto gate = server_.CreateGate();
    server_.On("/gate", [gate](const test_support::HttpRequest&) {
        gate->Enter();
        return test_support::HttpResponse::Ok("released");
    });

    auto done = std::make_shared<std::promise<int>>();
    auto future = done->get_future();
    auto request = MakeRequest("/gate", done);
    manager_->AddSession(request);
    ASSERT_TRUE(gate->WaitUntilEntered(std::chrono::seconds(5)));

    manager_->RemoveSession(request);
    manager_->RemoveSession(request);
    manager_->RemoveSession(request.get());
    manager_->RemoveSession(static_cast<CurlNetworkSession*>(nullptr));

    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(10)));
    gate->Release();
}

TEST_F(CurlManagerIntegrationTest, ShutdownWithActiveGatedRequest) {
    auto gate = server_.CreateGate();
    server_.On("/gate", [gate](const test_support::HttpRequest&) {
        gate->Enter();
        return test_support::HttpResponse::Ok("never-sent");
    });

    auto request = MakeRequest("/gate");
    manager_->AddSession(request);
    ASSERT_TRUE(gate->WaitUntilEntered(std::chrono::seconds(5)));

    manager_->Shutdown();
    EXPECT_FALSE(manager_->initialized());
    gate->Release();
}

TEST_F(CurlManagerIntegrationTest, OnLoopAddRemoveAndShutdown) {
    auto request = MakeRequest("/ok");
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();

    runner_->PostTask([this, request, done]() {
        EXPECT_TRUE(manager_->Initialize());
        manager_->AddSession(request);
        manager_->RemoveSession(request);
        manager_->Shutdown();
        done->set_value();
    });

    ASSERT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(10)));
    manager_->AddSession(request);
    manager_->RemoveSession(request);
}

TEST_F(CurlManagerIntegrationTest, ShutdownWithRecentlyAddedSessions) {
    for (int i = 0; i < 12; ++i) {
        auto request = MakeRequest("/slow");
        manager_->AddSession(request);
        if (i % 2 == 0)
            manager_->RemoveSession(request);
    }
    manager_->Shutdown();
}

}  // namespace
}  // namespace net
