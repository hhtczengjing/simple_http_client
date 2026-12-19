#include <gtest/gtest.h>

#include <simple_http_client/curl_http_request.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <list>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace net {
namespace {

namespace fs = std::filesystem;

std::wstring WidePath(const fs::path& path) {
    const std::string value = path.string();
    return std::wstring(value.begin(), value.end());
}

class TestRequest : public CurlHttpRequest {
public:
    TestRequest()
        : CurlHttpRequest("http://127.0.0.1:0", ContentCallback()) {}

    explicit TestRequest(const std::wstring& path,
                         const CompletionCallback& callback = {})
        : CurlHttpRequest("http://127.0.0.1:0", path.c_str(), callback) {}

    TestRequest(const std::wstring& path, long long range_start,
                const CompletionCallback& callback = {})
        : CurlHttpRequest("http://127.0.0.1:0", path.c_str(),
                          range_start, callback) {}

    using CurlHttpRequest::CreateCurlEasyHandle;
    using CurlHttpRequest::DestroyCurlEasyHandle;
    using CurlHttpRequest::OpenFileForRangeWrite;
    using CurlHttpRequest::OpenFileForWrite;
    using CurlHttpRequest::WriteCfgFile;
    using CurlHttpRequest::NotifyCompletion;
    using CurlHttpRequest::OnEasyHandleDestroyed;
    using CurlHttpRequest::OnError;
    using CurlHttpRequest::OnTransferDone;

    static size_t Header(void* ptr, size_t size, size_t count, void* data) {
        return WriteHeader(ptr, size, count, data);
    }
    static size_t Memory(void* ptr, size_t size, size_t count, void* data) {
        return WriteMemory(ptr, size, count, data);
    }
    static size_t File(void* ptr, size_t size, size_t count, void* data) {
        return WriteOSFile(ptr, size, count, data);
    }
    static size_t Range(void* ptr, size_t size, size_t count, void* data) {
        return WriteOSFileRange(ptr, size, count, data);
    }
    static int Progress(void* data, double total_down, double now_down,
                        double total_up, double now_up) {
        return ProgressCB(data, total_down, now_down, total_up, now_up);
    }

    void SetResult(CURLcode result) { result_ = result; }
    void SetPost(bool post) { post_ = post; }
    void SetUrl(const std::string& url) { url_ = url; }
    void SetTimeOld(std::chrono::steady_clock::time_point value) {
        time_old_ = value;
    }
    void SetCallbackMessageLoop() {
        callback_message_loop_ = std::make_shared<int>(1);
    }

    using CurlHttpRequest::cfg_file_handle_;
    using CurlHttpRequest::content_;
    using CurlHttpRequest::content_callback_;
    using CurlHttpRequest::download_file_path_;
    using CurlHttpRequest::file_callback_;
    using CurlHttpRequest::file_handle_;
    using CurlHttpRequest::progress_callback_;
    using CurlHttpRequest::range_start_;
    using CurlHttpRequest::response_code_;
    using CurlHttpRequest::rsp_head_;
    using CurlHttpRequest::speed_callback_;
    using CurlHttpRequest::transfer_callback_;
};

class CurlHttpRequestTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto unique = std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        root_ = fs::temp_directory_path() /
            ("simple_http_client_request_" + unique);
        fs::remove_all(root_);
        fs::create_directories(root_);
    }

    void TearDown() override {
        std::error_code error;
        fs::remove_all(root_, error);
    }

    fs::path root_;
};

TEST_F(CurlHttpRequestTest, MemoryWriterStoresBytesAndHandlesInvalidInputs) {
    TestRequest request;
    ASSERT_TRUE(request.content_);
    EXPECT_EQ(0u, request.content_length());
    EXPECT_NE(nullptr, request.content());

    EXPECT_EQ(3u, TestRequest::Memory(
        const_cast<char*>("abc"), 1, 3, &request));
    EXPECT_EQ(3u, request.content_length());
    EXPECT_EQ("abc", std::string(static_cast<const char*>(request.content()),
                                 request.content_length()));

    EXPECT_EQ(3u, TestRequest::Memory(
        const_cast<char*>("def"), 1, 3, &request));
    EXPECT_EQ(6u, request.content_length());

    EXPECT_EQ(0u, TestRequest::Memory(nullptr, 1, 1, &request));
    EXPECT_EQ(0u, TestRequest::Memory(
        const_cast<char*>("x"), 1, 1, nullptr));
    EXPECT_EQ(0u, TestRequest::Memory(
        const_cast<char*>("x"), 1, static_cast<size_t>(-1), &request));

    request.content_.reset();
    EXPECT_EQ(0u, request.content_length());
    EXPECT_EQ(nullptr, request.content());
    EXPECT_EQ(0u, TestRequest::Memory(
        const_cast<char*>("x"), 1, 1, &request));
}

TEST_F(CurlHttpRequestTest, HeaderWriterParsesStatusAndStoresRawHeaders) {
    TestRequest request;
    const std::string status = "HTTP/1.1 201 Created\r\n";
    EXPECT_EQ(status.size(),
              TestRequest::Header(const_cast<char*>(status.data()),
                                  1, status.size(), &request));
    EXPECT_EQ(201, request.response_code_);

    const std::string header = "X-Test: value";
    EXPECT_EQ(header.size(),
              TestRequest::Header(const_cast<char*>(header.data()),
                                  1, header.size(), &request));
    EXPECT_NE(std::string::npos, request.rsp_head_.find("X-Test: value\r\n"));
    EXPECT_EQ(request.rsp_head_, request.response_head());

    const std::string malformed = "HTTP/1.1 invalid\r\n";
    TestRequest::Header(const_cast<char*>(malformed.data()),
                        1, malformed.size(), &request);
    EXPECT_EQ(0, request.response_code_);

    EXPECT_EQ(0u, TestRequest::Header(nullptr, 1, 1, &request));
    EXPECT_EQ(0u, TestRequest::Header(
        const_cast<char*>("x"), 1, 1, nullptr));
    EXPECT_EQ(0u, TestRequest::Header(
        const_cast<char*>("x"), 1, static_cast<size_t>(-1), &request));
}

TEST_F(CurlHttpRequestTest, FileWriterCreatesParentsAndWritesBytes) {
    const auto path = root_ / "nested" / "download.bin";
    TestRequest request(WidePath(path));

    EXPECT_EQ(nullptr, request.content());
    EXPECT_EQ(0u, request.content_length());
    EXPECT_EQ(0u, TestRequest::File(
        const_cast<char*>("ignored"), 1, 0, &request));

    EXPECT_EQ(5u, TestRequest::File(
        const_cast<char*>("hello"), 1, 5, &request));
    ASSERT_TRUE(request.file_handle_);
    EXPECT_TRUE(request.OpenFileForWrite());
    request.file_handle_.reset();

    std::ifstream input(path, std::ios::binary);
    const std::string content((std::istreambuf_iterator<char>(input)),
                              std::istreambuf_iterator<char>());
    EXPECT_EQ("hello", content);

    const auto blocker = root_ / "blocker";
    std::ofstream block_file(blocker, std::ios::binary);
    block_file << "x";
    block_file.close();
    TestRequest invalid(WidePath(blocker / "child" / "file.bin"));
    EXPECT_FALSE(invalid.OpenFileForWrite());
}

TEST_F(CurlHttpRequestTest, RangeWriterUpdatesTempFileAndCheckpoint) {
    const auto path = root_ / "range.bin";
    auto temp_path = path;
    temp_path += ".tmp";
    auto cfg_path = path;
    cfg_path += ".cfg";
    {
        std::ofstream prefix(temp_path, std::ios::binary | std::ios::trunc);
        prefix << "prefix";
    }

    TestRequest request(WidePath(path), 6);
    EXPECT_EQ(6, request.range_start_);
    ASSERT_TRUE(request.OpenFileForRangeWrite());
    ASSERT_TRUE(request.file_handle_);
    ASSERT_TRUE(request.cfg_file_handle_);
    EXPECT_TRUE(request.OpenFileForRangeWrite());

    EXPECT_EQ(5u, TestRequest::Range(
        const_cast<char*>("world"), 1, 5, &request));
    EXPECT_EQ(11, request.range_start_);
    request.file_handle_.reset();
    request.cfg_file_handle_.reset();

    std::ifstream temp(temp_path, std::ios::binary);
    const std::string content((std::istreambuf_iterator<char>(temp)),
                              std::istreambuf_iterator<char>());
    EXPECT_EQ("prefixworld", content);

    std::ifstream cfg(cfg_path, std::ios::binary);
    long long saved_range = 0;
    cfg.read(reinterpret_cast<char*>(&saved_range), sizeof(saved_range));
    EXPECT_EQ(11, saved_range);

    EXPECT_EQ(0u, request.WriteCfgFile());

    TestRequest negative(WidePath(root_ / "negative.bin"), -10);
    EXPECT_EQ(0, negative.range_start_);

    const auto blocker = root_ / "range-blocker";
    std::ofstream block_file(blocker, std::ios::binary);
    block_file << "x";
    block_file.close();
    TestRequest invalid(WidePath(blocker / "range.bin"), 0);
    EXPECT_FALSE(invalid.OpenFileForRangeWrite());
}

TEST_F(CurlHttpRequestTest, RangeFailureAndDestroyCleanupPaths) {
    const auto cfg_blocked_path = root_ / "cfg-blocked.bin";
    auto cfg_directory = cfg_blocked_path;
    cfg_directory += ".cfg";
    fs::create_directories(cfg_directory);
    TestRequest cfg_request(WidePath(cfg_blocked_path), 0);
    EXPECT_FALSE(cfg_request.OpenFileForRangeWrite());

    const auto huge_path = root_ / "huge-range.bin";
    TestRequest huge_request(WidePath(huge_path),
                             std::numeric_limits<long long>::max());
    EXPECT_TRUE(huge_request.OpenFileForRangeWrite());
    huge_request.file_handle_.reset();
    huge_request.cfg_file_handle_.reset();

    const auto done_path = root_ / "done-range.bin";
    TestRequest done_request(WidePath(done_path), 0);
    ASSERT_TRUE(done_request.OpenFileForRangeWrite());
    done_request.OnTransferDone();
    EXPECT_EQ(nullptr, done_request.file_handle_);
    EXPECT_EQ(nullptr, done_request.cfg_file_handle_);

    const auto destroy_path = root_ / "destroy-range.bin";
    TestRequest destroy_request(WidePath(destroy_path), 0);
    ASSERT_TRUE(destroy_request.OpenFileForRangeWrite());
    destroy_request.OnEasyHandleDestroyed();
    EXPECT_EQ(nullptr, destroy_request.file_handle_);
    EXPECT_EQ(nullptr, destroy_request.cfg_file_handle_);

#ifndef _WIN32
    const std::wstring invalid_wide(1, static_cast<wchar_t>(0xD800));
    TestRequest invalid_path(invalid_wide);
    EXPECT_FALSE(invalid_path.OpenFileForWrite());
    TestRequest invalid_range(invalid_wide, 0);
    EXPECT_FALSE(invalid_range.OpenFileForRangeWrite());
#endif
}

TEST_F(CurlHttpRequestTest, CompletionIsOnceOnlyAndHonoursCallbacks) {
    int content_calls = 0;
    int transfer_calls = 0;
    int release_calls = 0;
    int received_status = -1;

    {
        TestRequest request;
        request.SetResult(CURLE_OK);
        request.response_code_ = 200;
        request.content_callback_ =
            [&](const std::shared_ptr<std::string>& content,
                bool succeeded, int status) {
                ++content_calls;
                EXPECT_TRUE(succeeded);
                EXPECT_EQ(200, status);
                received_status = status;
                EXPECT_EQ("body", *content);
                throw std::runtime_error("callback exception");
            };
        request.transfer_callback_ =
            [&](double, double, double, double) {
                ++transfer_calls;
                throw std::runtime_error("transfer callback failure");
            };
        request.attach_release([&]() { ++release_calls; });
        *request.content_ = "body";

        request.NotifyCompletion();
        request.NotifyCompletion();
    }

    EXPECT_EQ(1, content_calls);
    EXPECT_EQ(1, transfer_calls);
    EXPECT_EQ(200, received_status);
    EXPECT_EQ(1, release_calls);
}

TEST_F(CurlHttpRequestTest, CompletionPreservesTransportFailureCode) {
    TestRequest request;
    int status = 0;
    request.SetResult(CURLE_COULDNT_CONNECT);
    request.response_code_ = 0;
    request.content_callback_ =
        [&](const std::shared_ptr<std::string>&, bool succeeded, int code) {
            EXPECT_FALSE(succeeded);
            status = code;
        };

    request.NotifyCompletion();
    EXPECT_EQ(CURLE_COULDNT_CONNECT, status);
}

TEST_F(CurlHttpRequestTest, FileCompletionUsesFileCallback) {
    const auto path = root_ / "callback.bin";
    TestRequest request(WidePath(path));
    int callback_calls = 0;
    bool callback_success = false;
    request.SetResult(CURLE_OK);
    request.response_code_ = 200;
    request.file_callback_ = [&](bool succeeded, int status) {
        ++callback_calls;
        callback_success = succeeded && status == 200;
        throw std::runtime_error("file callback failure");
    };

    request.NotifyCompletion();
    EXPECT_EQ(1, callback_calls);
    EXPECT_TRUE(callback_success);
}

TEST_F(CurlHttpRequestTest, ProgressCallbacksCoverThrottledAndMessageLoopPaths) {
    TestRequest request;
    int progress_calls = 0;
    int speed_calls = 0;
    double last_now_up = 0;
    double last_now_down = 0;
    request.progress_callback_ =
        [&](double total_up, double now_up,
            double total_down, double now_down) {
            ++progress_calls;
            EXPECT_EQ(200, total_up);
            EXPECT_EQ(100, total_down);
            last_now_up = now_up;
            last_now_down = now_down;
        };
    request.speed_callback_ = [&](double, double) { ++speed_calls; };

    TestRequest::Progress(&request, 100, 50, 200, 25);
    EXPECT_EQ(1, progress_calls);
    EXPECT_EQ(1, speed_calls);
    EXPECT_EQ(25, last_now_up);
    EXPECT_EQ(50, last_now_down);

    TestRequest::Progress(&request, 100, 60, 200, 30);
    EXPECT_EQ(2, progress_calls);
    EXPECT_EQ(1, speed_calls);

    request.SetCallbackMessageLoop();
    request.SetTimeOld(std::chrono::steady_clock::now() -
                       std::chrono::seconds(1));
    TestRequest::Progress(&request, 100, 70, 200, 35);
    EXPECT_EQ(3, progress_calls);
    EXPECT_EQ(2, speed_calls);
}

TEST_F(CurlHttpRequestTest, BaseBuildersAndEasyHandleLifecycle) {
    TestRequest request;
    request.AddHeaderField("X-Test", "value");
    request.AddHeaderField(std::string("Host"), std::string("example.com"));
    request.ClearHeaderFields();

    EXPECT_TRUE(request.SetPostFields("a=b", 3));
    EXPECT_TRUE(request.SetPostFields(nullptr, 0));
    EXPECT_TRUE(request.SetPostFields("binary\0data", 11));

    EXPECT_TRUE(request.AddForm("field", "value"));
    EXPECT_TRUE(request.AddForm("binary", "abc", 3));
    EXPECT_FALSE(request.AddForm(nullptr, "value"));
    EXPECT_FALSE(request.AddForm("binary", nullptr, 3));
    EXPECT_FALSE(request.AddForm("binary", "abc", 0));

    const auto upload = root_ / "upload.txt";
    {
        std::ofstream output(upload, std::ios::binary);
        output << "upload-content";
    }
    EXPECT_TRUE(request.AddFormFile("file", upload.string().c_str()));
    EXPECT_FALSE(request.AddFormFile("file", (root_ / "missing").string().c_str()));
    EXPECT_FALSE(request.AddFormFile(nullptr, upload.string().c_str()));

    request.SetProxy(Proxy{});
    Proxy proxy;
    proxy.type = ProxyHttp11;
    proxy.host = "127.0.0.1";
    proxy.port = 8080;
    proxy.user = "user";
    proxy.pass = "pass";
    request.SetProxy(proxy);
    request.SetTimeout(1000);
    request.SetCaBundleFile("ca.pem");
    request.SetLowSpeed(0, 0);
    request.SetIPResolve(CURL_IPRESOLVE_V4);

    EXPECT_FALSE(request.SetCookie("a=b"));
    std::list<std::string> cookies;
    EXPECT_FALSE(request.GetCookieList(cookies));
    EXPECT_FALSE(request.SetCookieList({"a=b"}));
    EXPECT_FALSE(request.SetReferer("http://example.com"));
    EXPECT_FALSE(request.SetReferer(std::string("http://example.com")));

    ASSERT_TRUE(request.CreateCurlEasyHandle());
    EXPECT_TRUE(request.SetCookie("a=b"));
    EXPECT_TRUE(request.SetCookieList({"a=b"}));
    EXPECT_TRUE(request.SetReferer("http://example.com"));
    EXPECT_TRUE(request.SetReferer(std::string("http://example.com")));
    EXPECT_TRUE(request.SetCookieList(
        {"Set-Cookie: a=b; Path=/; Domain=example.com"}));
    EXPECT_TRUE(request.GetCookieList(cookies));
    EXPECT_FALSE(cookies.empty());
    request.OnTransferDone();
    request.DestroyCurlEasyHandle();
}

TEST_F(CurlHttpRequestTest, FileAndRangeEasyHandleLifecycle) {
    const auto file_path = root_ / "easy-file.bin";
    TestRequest file_request(WidePath(file_path));
    file_request.progress_callback_ = [](double, double, double, double) {};
    ASSERT_TRUE(file_request.CreateCurlEasyHandle());
    ASSERT_TRUE(file_request.OpenFileForWrite());
    file_request.OnTransferDone();
    EXPECT_EQ(nullptr, file_request.file_handle_);
    file_request.DestroyCurlEasyHandle();

    const auto range_path = root_ / "easy-range.bin";
    TestRequest range_request(WidePath(range_path), 4);
    ASSERT_TRUE(range_request.CreateCurlEasyHandle());
    ASSERT_TRUE(range_request.OpenFileForRangeWrite());
    ASSERT_TRUE(range_request.cfg_file_handle_);
    range_request.OnError();
    EXPECT_EQ(nullptr, range_request.file_handle_);
    EXPECT_EQ(nullptr, range_request.cfg_file_handle_);
    range_request.DestroyCurlEasyHandle();
}

TEST_F(CurlHttpRequestTest, PostAndHttpsEasyHandleConfigurationPaths) {
    TestRequest post_request;
    post_request.SetPost(true);
    post_request.SetTimeout(1000);
    post_request.SetPostFields("a=b", 3);
    ASSERT_TRUE(post_request.CreateCurlEasyHandle());
    post_request.DestroyCurlEasyHandle();

    TestRequest form_request;
    form_request.SetPost(true);
    ASSERT_TRUE(form_request.AddForm("field", "value"));
    ASSERT_TRUE(form_request.CreateCurlEasyHandle());
    form_request.DestroyCurlEasyHandle();

    TestRequest https_request;
    https_request.SetUrl("https://example.com");
    https_request.AddHeaderField("Host", "nosup-hz1.127.net");
    https_request.SetIPResolve(CURL_IPRESOLVE_WHATEVER);
    ASSERT_TRUE(https_request.CreateCurlEasyHandle());
    https_request.DestroyCurlEasyHandle();
}

}  // namespace
}  // namespace net
