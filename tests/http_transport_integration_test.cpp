// Deterministic loopback integration tests for the HTTP transport.
// No external network access is required.

#include <simple_http_client/curl_http_request.h>
#include <simple_http_client/session_manager.h>
#include <simple_http_client/simple_http_client.h>

#include "http_request_sync.h"
#include "http_trans_thread.h"
#include "test_http_server.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            std::cerr << "CHECK failed at " << __FILE__ << ':' << __LINE__     \
                      << ": " #condition "\n";                                 \
            ++g_failures;                                                      \
        }                                                                      \
    } while (0)

using test_support::TestHttpServer;

void TestDirectRequests(const TestHttpServer& server) {
    using simple_http_client::SimpleHttpClient;

    auto response = SimpleHttpClient::GetDetailed(server.url("/ok"));
    CHECK(response.status_code == 200);
    CHECK(response.body == "hello-world");
    CHECK(response.error_message.empty());
    CHECK(response.headers.count("X-Test") == 1);

    auto headers = response.GetHeaders();
    CHECK(headers["X-Test"] == "present");
    CHECK(response.IsSuccessful());
    CHECK(response.GetBody() == "hello-world");

    const std::map<std::string, std::string> custom{
        {"X-Custom-Header", "header-value"}};
    const std::string echoed =
        SimpleHttpClient::GetWithHeaders(server.url("/echo-header"), custom);
    CHECK(echoed == "header-value");

    const std::map<std::string, std::string> params{
        {"name", "张三"}, {"message", "hello world"}};
    auto post = SimpleHttpClient::PostDetailedWithHeaders(
        server.url("/post"), custom, params);
    CHECK(post.status_code == 200);
    CHECK(post.body.find("name=") != std::string::npos);
    CHECK(post.body.find("message=hello%20world") != std::string::npos);
    CHECK(post.headers.count("X-Request-Header") == 1);
    CHECK(post.headers.at("X-Request-Header") == "header-value");

    auto missing = SimpleHttpClient::GetDetailed(server.url("/status"));
    CHECK(missing.status_code == 404);
    CHECK(!missing.IsSuccess());

    auto redirected = SimpleHttpClient::GetDetailed(server.url("/redirect"));
    CHECK(redirected.status_code == 200);
    CHECK(redirected.body == "hello-world");
}

void TestDownload(const TestHttpServer& server) {
    using simple_http_client::SimpleHttpClient;

    const auto unique = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto path = std::filesystem::temp_directory_path() /
        ("simple_http_client_download_" + unique + ".bin");

    CHECK(SimpleHttpClient::Download(server.url("/ok"), path.string()));

    std::ifstream input(path, std::ios::binary);
    const std::string content(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    CHECK(content == "hello-world");
    input.close();

    std::error_code error;
    std::filesystem::remove(path, error);

    const auto invalid_path = std::filesystem::temp_directory_path() /
        ("simple_http_client_missing_" + unique) / "download.bin";
    CHECK(!SimpleHttpClient::Download(server.url("/ok"), invalid_path.string()));
    CHECK(!SimpleHttpClient::Download(server.url("/ok"), ""));
}

void TestDirectTimeout(const TestHttpServer& server) {
    using simple_http_client::SimpleHttpClient;
    const long original = SimpleHttpClient::GetTimeout();
    SimpleHttpClient::SetTimeout(80);
    const auto start = std::chrono::steady_clock::now();
    auto response = SimpleHttpClient::GetDetailed(server.url("/slow"));
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start);
    CHECK(response.HasError());
    CHECK(elapsed < std::chrono::seconds(5));
    SimpleHttpClient::SetTimeout(original);
}

void TestConcurrentDirectRequests(const TestHttpServer& server) {
    using simple_http_client::SimpleHttpClient;
    std::atomic<int> successes{0};
    std::vector<std::thread> threads;
    for (int i = 0; i < 6; ++i) {
        threads.emplace_back([&]() {
            auto response = SimpleHttpClient::GetDetailed(server.url("/ok"));
            if (response.status_code == 200 && response.body == "hello-world")
                ++successes;
        });
    }
    for (auto& thread : threads)
        thread.join();
    CHECK(successes.load() == 6);
}

void TestAsyncRequests(const TestHttpServer& server) {
    using simple_http_client::HttpResponse;
    using simple_http_client::SimpleHttpClient;

    auto done = std::make_shared<std::promise<HttpResponse>>();
    auto future = done->get_future();
    SimpleHttpClient::GetAsync(server.url("/ok"), [done](const HttpResponse& response) {
        try {
            done->set_value(response);
        } catch (...) {
        }
    });
    const bool async_ready =
        future.wait_for(std::chrono::seconds(10)) == std::future_status::ready;
    CHECK(async_ready);
    if (async_ready) {
        const HttpResponse response = future.get();
        CHECK(response.status_code == 200);
        CHECK(response.body == "hello-world");
    }

    const std::map<std::string, std::string> post_headers{
        {"X-Custom-Header", "async-header"}};
    const std::map<std::string, std::string> post_params{
        {"async", "yes"}, {"message", "hello world"}};
    auto post_done = std::make_shared<std::promise<HttpResponse>>();
    auto post_future = post_done->get_future();
    SimpleHttpClient::PostAsyncWithHeaders(
        server.url("/post"), post_headers, post_params,
        [post_done](const HttpResponse& response) {
            try {
                post_done->set_value(response);
            } catch (...) {
            }
        });
    const bool post_ready =
        post_future.wait_for(std::chrono::seconds(10)) ==
        std::future_status::ready;
    CHECK(post_ready);
    if (post_ready) {
        const auto response = post_future.get();
        CHECK(response.status_code == 200);
        CHECK(response.body.find("async=yes") != std::string::npos);
        CHECK(response.body.find("message=hello%20world") != std::string::npos);
        CHECK(response.headers.count("X-Request-Header") == 1);
    }

    // A synchronous request from the callback thread must not wait on the
    // blocked HTTP/curl thread.
    auto callback_done = std::make_shared<std::promise<bool>>();
    auto callback_future = callback_done->get_future();
    SimpleHttpClient::GetAsync(server.url("/ok"),
        [&server, callback_done](const HttpResponse&) {
            auto sync = SimpleHttpClient::GetDetailed(server.url("/ok"));
            try {
                callback_done->set_value(sync.status_code == 200 &&
                                         sync.body == "hello-world");
            } catch (...) {
            }
        });
    const bool callback_ready =
        callback_future.wait_for(std::chrono::seconds(15)) ==
        std::future_status::ready;
    CHECK(callback_ready);
    if (callback_ready)
        CHECK(callback_future.get());

    constexpr int kCount = 8;
    std::atomic<int> completed{0};
    std::promise<void> all_done;
    auto all_future = all_done.get_future();
    for (int i = 0; i < kCount; ++i) {
        SimpleHttpClient::GetAsync(server.url("/ok"),
            [&completed, &all_done, kCount](const HttpResponse& response) {
                if (response.status_code == 200)
                    ++completed;
                if (completed.load() == kCount) {
                    try {
                        all_done.set_value();
                    } catch (...) {
                    }
                }
            });
    }
    CHECK(all_future.wait_for(std::chrono::seconds(15)) ==
          std::future_status::ready);
    CHECK(completed.load() == kCount);
}

void TestHttpsRequests(TestHttpServer& trusted_server) {
    using simple_http_client::HttpResponse;
    using simple_http_client::SimpleHttpClient;

    auto response = SimpleHttpClient::GetDetailed(trusted_server.url("/ok"));
    CHECK(response.status_code == 200);
    CHECK(response.body == "hello-world");
    CHECK(response.error_message.empty());

    auto done = std::make_shared<std::promise<HttpResponse>>();
    auto future = done->get_future();
    SimpleHttpClient::GetAsync(
        trusted_server.url("/ok"), [done](const HttpResponse& async_response) {
            try {
                done->set_value(async_response);
            } catch (...) {
            }
        });
    const bool ready =
        future.wait_for(std::chrono::seconds(10)) == std::future_status::ready;
    CHECK(ready);
    if (ready) {
        const auto async_response = future.get();
        CHECK(async_response.status_code == 200);
        CHECK(async_response.body == "hello-world");
    }

    simple_http_client::HttpRequestSync sync_request;
    const auto trusted_sync = sync_request.Execute(trusted_server.url("/ok"));
    CHECK(trusted_sync.completed);
    CHECK(trusted_sync.status_code == 200);
    CHECK(trusted_sync.body == "hello-world");
    CHECK(trusted_sync.error_message.empty());

    // A different self-signed certificate must not be accepted when only the
    // first test CA is trusted.
    TestHttpServer untrusted_server;
    InstallDefaultRoutes(untrusted_server);
    CHECK(untrusted_server.StartHttps());
    if (untrusted_server.valid()) {
        auto rejected =
            SimpleHttpClient::GetDetailed(untrusted_server.url("/ok"));
        CHECK(rejected.HasError());

        auto rejected_done = std::make_shared<std::promise<HttpResponse>>();
        auto rejected_future = rejected_done->get_future();
        SimpleHttpClient::GetAsync(
            untrusted_server.url("/ok"),
            [rejected_done](const HttpResponse& response) {
                try {
                    rejected_done->set_value(response);
                } catch (...) {
                }
            });
        const bool rejected_ready =
            rejected_future.wait_for(std::chrono::seconds(10)) ==
            std::future_status::ready;
        CHECK(rejected_ready);
        if (rejected_ready)
            CHECK(rejected_future.get().HasError());

        const auto rejected_sync =
            sync_request.Execute(untrusted_server.url("/ok"));
        CHECK(rejected_sync.completed);
        CHECK(!rejected_sync.error_message.empty());

        untrusted_server.Stop();
    }
}

void TestSyncOverAsync(const TestHttpServer& server) {
    simple_http_client::HttpRequestSync request;
    auto response = request.Execute(server.url("/ok"));
    CHECK(response.completed);
    CHECK(response.status_code == 200);
    CHECK(response.body == "hello-world");
    CHECK(response.error_message.empty());
}

void TestManagerLifecycle(const TestHttpServer& server) {
    for (int iteration = 0; iteration < 5; ++iteration) {
        auto manager = net::CreateSessionManager(
            std::make_shared<int>(iteration));
        manager->Initialize();
        CHECK(manager->IsInitialized());

        auto request = std::make_shared<net::CurlHttpRequest>(
            server.url("/slow"),
            [](const std::shared_ptr<std::string>&, bool, int) {},
            nullptr, nullptr, nullptr, false);
        request->SetTimeout(5000);
        manager->AddSession(request);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        if (iteration % 2 == 0)
            manager->RemoveSession(request.get());
        manager->Shutdown();
        manager->Shutdown();
        CHECK(!manager->IsInitialized());
    }
}

void TestRequestCaptureAndGate(TestHttpServer& server) {
    auto gate = server.CreateGate();
    server.On("/gate", [gate](const test_support::HttpRequest&) {
        gate->Enter();
        return test_support::HttpResponse::Ok("gate-body");
    });

    auto done = std::make_shared<std::promise<simple_http_client::HttpResponse>>();
    auto future = done->get_future();
    simple_http_client::SimpleHttpClient::GetAsync(
        server.url("/gate"), [done](const simple_http_client::HttpResponse& response) {
            try {
                done->set_value(response);
            } catch (...) {
            }
        });

    CHECK(gate->WaitUntilEntered(std::chrono::seconds(5)));
    gate->Release();

    const bool ready =
        future.wait_for(std::chrono::seconds(10)) == std::future_status::ready;
    CHECK(ready);
    if (ready) {
        const auto response = future.get();
        CHECK(response.status_code == 200);
        CHECK(response.body == "gate-body");
    }

    bool captured = false;
    for (const auto& request : server.requests()) {
        if (request.path == "/gate") {
            captured = request.method == "GET" &&
                       request.Header("Accept") != "";
        }
    }
    CHECK(captured);
    server.RemoveRoute("/gate");
}

} // namespace

int main() {
    TestHttpServer server;
    test_support::InstallDefaultRoutes(server);
    if (!server.Start()) {
        std::cerr << "Failed to start loopback HTTP server\n";
        return 1;
    }

    TestHttpServer tls_server;
    test_support::InstallDefaultRoutes(tls_server);
    if (!tls_server.StartHttps()) {
        std::cerr << "Failed to start loopback HTTPS server\n";
        server.Stop();
        return 1;
    }

    const auto ca_path = std::filesystem::temp_directory_path() /
        ("simple_http_client_test_ca_" +
         std::to_string(std::chrono::steady_clock::now()
                            .time_since_epoch().count()) + ".pem");
    {
        std::ofstream ca_file(ca_path, std::ios::binary | std::ios::trunc);
        ca_file << tls_server.certificate_pem();
    }
    simple_http_client::SimpleHttpClient::SetCaBundleFile(ca_path.string());

    try {
        TestDirectRequests(server);
        TestDownload(server);
        TestDirectTimeout(server);
        TestConcurrentDirectRequests(server);
        TestAsyncRequests(server);
        TestHttpsRequests(tls_server);
        TestSyncOverAsync(server);
        TestManagerLifecycle(server);
        TestRequestCaptureAndGate(server);
    } catch (const std::exception& error) {
        std::cerr << "Unhandled exception: " << error.what() << "\n";
        ++g_failures;
    }

    net::HttpTransThread::GetInstance().Stop();
    simple_http_client::SimpleHttpClient::SetCaBundleFile("");
    tls_server.Stop();
    server.Stop();
    std::error_code remove_error;
    std::filesystem::remove(ca_path, remove_error);

    if (g_failures != 0) {
        std::cerr << g_failures << " integration check(s) failed\n";
        return 1;
    }
    std::cout << "HTTP transport integration tests passed\n";
    return 0;
}
