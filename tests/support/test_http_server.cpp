#include "test_http_server.h"
#include "test_certificate.h"

#include <openssl/pem.h>
#include <openssl/ssl.h>

#include <algorithm>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketType = SOCKET;
constexpr SocketType kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketType = int;
constexpr SocketType kInvalidSocket = -1;
#endif

namespace test_support {

namespace {

void CloseSocket(SocketType socket) {
    if (socket == kInvalidSocket)
        return;
#ifdef _WIN32
    closesocket(socket);
#else
    close(socket);
#endif
}

std::string LowerCopy(std::string value) {
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    }
    return value;
}

std::string Trim(const std::string& value) {
    size_t begin = 0;
    while (begin < value.size() &&
           (value[begin] == ' ' || value[begin] == '\t')) {
        ++begin;
    }
    size_t end = value.size();
    while (end > begin &&
           (value[end - 1] == '\r' || value[end - 1] == '\n' ||
            value[end - 1] == ' ' || value[end - 1] == '\t')) {
        --end;
    }
    return value.substr(begin, end - begin);
}

int ReceiveData(SocketType socket, SSL* ssl, char* buffer, int length) {
    if (ssl != nullptr)
        return SSL_read(ssl, buffer, length);
    return recv(socket, buffer, length, 0);
}

bool SendAll(SocketType socket, SSL* ssl, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const size_t remaining =
            std::min<size_t>(data.size() - sent, 16 * 1024 * 1024);
        const int result = ssl != nullptr
            ? SSL_write(ssl, data.data() + sent,
                        static_cast<int>(remaining))
            : send(socket, data.data() + sent,
                   static_cast<int>(remaining), 0);
        if (result <= 0)
            return false;
        sent += static_cast<size_t>(result);
    }
    return true;
}

bool ConfigureTlsContext(SSL_CTX* context,
                         const TestCertificate& certificate) {
    BIO* certificate_bio = BIO_new_mem_buf(
        certificate.certificate_pem.data(),
        static_cast<int>(certificate.certificate_pem.size()));
    BIO* key_bio = BIO_new_mem_buf(
        certificate.private_key_pem.data(),
        static_cast<int>(certificate.private_key_pem.size()));
    if (certificate_bio == nullptr || key_bio == nullptr) {
        BIO_free(certificate_bio);
        BIO_free(key_bio);
        return false;
    }

    X509* x509 = PEM_read_bio_X509(certificate_bio, nullptr, nullptr, nullptr);
    EVP_PKEY* key =
        PEM_read_bio_PrivateKey(key_bio, nullptr, nullptr, nullptr);
    BIO_free(certificate_bio);
    BIO_free(key_bio);

    if (x509 == nullptr || key == nullptr) {
        X509_free(x509);
        EVP_PKEY_free(key);
        return false;
    }

    const bool ok =
        SSL_CTX_use_certificate(context, x509) == 1 &&
        SSL_CTX_use_PrivateKey(context, key) == 1 &&
        SSL_CTX_check_private_key(context) == 1;
    X509_free(x509);
    EVP_PKEY_free(key);
    return ok;
}

const char* ReasonPhrase(int status) {
    switch (status) {
    case 200: return "OK";
    case 201: return "Created";
    case 204: return "No Content";
    case 301: return "Moved Permanently";
    case 302: return "Found";
    case 304: return "Not Modified";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 408: return "Request Timeout";
    case 500: return "Internal Server Error";
    case 502: return "Bad Gateway";
    case 503: return "Service Unavailable";
    default: return "Unknown";
    }
}

} // namespace

std::string HttpRequest::Header(const std::string& name) const {
    const auto it = headers.find(LowerCopy(name));
    return it == headers.end() ? std::string() : it->second;
}

HttpResponse HttpResponse::Ok(std::string response_body) {
    HttpResponse response;
    response.status = 200;
    response.body = std::move(response_body);
    return response;
}

HttpResponse HttpResponse::Status(int status_code, std::string response_body) {
    HttpResponse response;
    response.status = status_code;
    response.body = std::move(response_body);
    return response;
}

HttpResponse HttpResponse::Redirect(std::string location, int status_code) {
    HttpResponse response;
    response.status = status_code;
    response.headers["Location"] = std::move(location);
    return response;
}

HttpResponse HttpResponse::CloseWithoutResponse() {
    HttpResponse response;
    response.close_without_response = true;
    return response;
}

RequestGate::RequestGate()
    : entered_future_(entered_promise_.get_future().share()) {
}

bool RequestGate::WaitUntilEntered(std::chrono::milliseconds timeout) {
    if (entered_future_.wait_for(timeout) != std::future_status::ready)
        return false;
    std::lock_guard<std::mutex> lock(mutex_);
    return entered_;
}

void RequestGate::Enter() {
    std::unique_lock<std::mutex> lock(mutex_);
    if (!entered_) {
        entered_ = true;
        try {
            entered_promise_.set_value();
        } catch (...) {
        }
    }
    cv_.wait(lock, [this]() { return released_; });
}

void RequestGate::Release() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        released_ = true;
    }
    cv_.notify_all();
}

bool RequestGate::released() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return released_;
}

class TestHttpServer::Impl {
public:
    Impl() = default;

    ~Impl() {
        Stop();
    }

    bool Start(int requested_port) {
        return StartInternal(requested_port, false);
    }

    bool StartHttps(int requested_port) {
        return StartInternal(requested_port, true);
    }

    bool StartInternal(int requested_port, bool use_tls) {
        if (running_.load())
            return true;

#ifndef _WIN32
        // Writing a response after the client closed its socket must not kill
        // the test process with SIGPIPE.
        std::signal(SIGPIPE, SIG_IGN);
#endif

        stopping_.store(false);
        tls_ = use_tls;
        if (use_tls) {
            certificate_ = GenerateTestCertificate();
            if (!certificate_.valid()) {
                Stop();
                return false;
            }
            ssl_context_ = SSL_CTX_new(TLS_server_method());
            if (ssl_context_ == nullptr ||
                SSL_CTX_set_min_proto_version(ssl_context_, TLS1_2_VERSION) != 1 ||
                !ConfigureTlsContext(ssl_context_, certificate_)) {
                Stop();
                return false;
            }
        }

#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            Stop();
            return false;
        }
        wsa_started_ = true;
#endif

        listen_socket_ = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_socket_ == kInvalidSocket) {
            Stop();
            return false;
        }

        int reuse = 1;
        setsockopt(listen_socket_, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(static_cast<uint16_t>(requested_port));
        if (bind(listen_socket_, reinterpret_cast<sockaddr*>(&address),
                 sizeof(address)) != 0) {
            Stop();
            return false;
        }

#ifdef _WIN32
        int length = sizeof(address);
#else
        socklen_t length = sizeof(address);
#endif
        if (getsockname(listen_socket_, reinterpret_cast<sockaddr*>(&address),
                        &length) != 0) {
            Stop();
            return false;
        }
        port_ = ntohs(address.sin_port);

        if (listen(listen_socket_, 64) != 0) {
            Stop();
            return false;
        }

        stopping_.store(false);
        running_.store(true);
        accept_thread_ = std::thread([this]() { AcceptLoop(); });
        return true;
    }

    void Stop() {
        bool expected = false;
        if (!stopping_.compare_exchange_strong(expected, true)) {
            if (accept_thread_.joinable() &&
                accept_thread_.get_id() != std::this_thread::get_id()) {
                accept_thread_.join();
            }
            return;
        }

        ReleaseAllGates();

        // shutdown() wakes accept()/recv() on platforms where close() alone
        // does not interrupt a blocking call in another thread.
#ifdef _WIN32
        shutdown(listen_socket_, SD_BOTH);
#else
        shutdown(listen_socket_, SHUT_RDWR);
#endif
        {
            std::lock_guard<std::mutex> lock(socket_mutex_);
            for (SocketType socket : active_sockets_) {
#ifdef _WIN32
                shutdown(socket, SD_BOTH);
#else
                shutdown(socket, SHUT_RDWR);
#endif
            }
        }
        // Do not write listen_socket_ while AcceptLoop may still read it.
        CloseSocket(listen_socket_);

        if (accept_thread_.joinable()) {
            if (accept_thread_.get_id() != std::this_thread::get_id())
                accept_thread_.join();
            else
                accept_thread_.detach();
        }

        std::vector<std::thread> connections;
        {
            std::lock_guard<std::mutex> lock(connection_mutex_);
            connections = std::move(connection_threads_);
        }
        for (auto& thread : connections) {
            if (thread.joinable() &&
                thread.get_id() != std::this_thread::get_id()) {
                thread.join();
            } else if (thread.joinable()) {
                thread.detach();
            }
        }

        running_.store(false);
        port_ = 0;

        if (ssl_context_ != nullptr) {
            SSL_CTX_free(ssl_context_);
            ssl_context_ = nullptr;
        }

#ifdef _WIN32
        if (wsa_started_) {
            WSACleanup();
            wsa_started_ = false;
        }
#endif
    }

    bool valid() const { return running_.load(); }
    bool tls() const { return tls_; }
    int port() const { return port_; }
    const std::string& certificate_pem() const {
        return certificate_.certificate_pem;
    }

    void On(const std::string& path, HttpRequestHandler handler) {
        std::lock_guard<std::mutex> lock(route_mutex_);
        routes_[path] = std::move(handler);
    }

    void RemoveRoute(const std::string& path) {
        std::lock_guard<std::mutex> lock(route_mutex_);
        routes_.erase(path);
    }

    std::vector<HttpRequest> requests() const {
        std::lock_guard<std::mutex> lock(request_mutex_);
        return requests_;
    }

    void ClearRequests() {
        std::lock_guard<std::mutex> lock(request_mutex_);
        requests_.clear();
    }

    std::shared_ptr<RequestGate> CreateGate() {
        auto gate = std::make_shared<RequestGate>();
        std::lock_guard<std::mutex> lock(gate_mutex_);
        gates_.push_back(gate);
        return gate;
    }

    void ReleaseAllGates() {
        std::vector<std::shared_ptr<RequestGate>> gates;
        {
            std::lock_guard<std::mutex> lock(gate_mutex_);
            gates = gates_;
        }
        for (auto& gate : gates)
            gate->Release();
    }

private:
    void TrackClientSocket(SocketType socket) {
        std::lock_guard<std::mutex> lock(socket_mutex_);
        active_sockets_.push_back(socket);
    }

    void UntrackClientSocket(SocketType socket) {
        std::lock_guard<std::mutex> lock(socket_mutex_);
        active_sockets_.erase(
            std::remove(active_sockets_.begin(), active_sockets_.end(), socket),
            active_sockets_.end());
    }

    void AcceptLoop() {
        while (!stopping_.load()) {
            const SocketType connection =
                accept(listen_socket_, nullptr, nullptr);
            if (connection == kInvalidSocket)
                break;

            TrackClientSocket(connection);
            std::lock_guard<std::mutex> lock(connection_mutex_);
            if (stopping_.load()) {
                UntrackClientSocket(connection);
                CloseSocket(connection);
                break;
            }
            connection_threads_.emplace_back(
                [this, connection]() { HandleConnection(connection); });
        }
    }

    void HandleConnection(SocketType socket) {
        SSL* ssl = nullptr;
        if (ssl_context_ != nullptr) {
            ssl = SSL_new(ssl_context_);
            if (ssl == nullptr || SSL_set_fd(ssl, static_cast<int>(socket)) == 0 ||
                SSL_accept(ssl) <= 0) {
                SSL_free(ssl);
                UntrackClientSocket(socket);
                CloseSocket(socket);
                return;
            }
        }

        HttpRequest request;
        if (!ReadRequest(socket, ssl, request)) {
            SSL_free(ssl);
            UntrackClientSocket(socket);
            CloseSocket(socket);
            return;
        }

        {
            std::lock_guard<std::mutex> lock(request_mutex_);
            requests_.push_back(request);
        }

        HttpRequestHandler handler;
        {
            std::lock_guard<std::mutex> lock(route_mutex_);
            const auto it = routes_.find(request.path);
            if (it != routes_.end())
                handler = it->second;
        }

        HttpResponse response;
        if (handler) {
            try {
                response = handler(request);
            } catch (const std::exception& error) {
                response = HttpResponse::Status(
                    500, std::string("handler exception: ") + error.what());
            } catch (...) {
                response = HttpResponse::Status(500, "handler exception");
            }
        } else {
            response = HttpResponse::Status(404, "unknown");
        }

        if (response.close_without_response) {
            SSL_free(ssl);
            UntrackClientSocket(socket);
            CloseSocket(socket);
            return;
        }

        if (response.reason.empty())
            response.reason = ReasonPhrase(response.status);

        const auto has_header = [&response](const std::string& name) {
            const std::string lower = LowerCopy(name);
            for (const auto& header : response.headers) {
                if (LowerCopy(header.first) == lower)
                    return true;
            }
            return false;
        };

        if (!has_header("Content-Type"))
            response.headers["Content-Type"] = "text/plain";
        if (!has_header("Content-Length"))
            response.headers["Content-Length"] =
                std::to_string(response.body.size());
        if (!has_header("Connection"))
            response.headers["Connection"] = "close";

        std::ostringstream output;
        output << "HTTP/1.1 " << response.status << ' '
               << response.reason << "\r\n";
        for (const auto& header : response.headers)
            output << header.first << ": " << header.second << "\r\n";
        output << "\r\n" << response.body;

        SendAll(socket, ssl, output.str());
        SSL_free(ssl);
        UntrackClientSocket(socket);
        CloseSocket(socket);
    }

    static bool ReadRequest(SocketType socket, SSL* ssl,
                            HttpRequest& request) {
        std::string data;
        char buffer[4096];
        size_t header_end = std::string::npos;

        while (data.size() < 64 * 1024) {
            const int received =
                ReceiveData(socket, ssl, buffer, sizeof(buffer));
            if (received <= 0)
                return false;
            data.append(buffer, static_cast<size_t>(received));
            header_end = data.find("\r\n\r\n");
            if (header_end != std::string::npos)
                break;
        }
        if (header_end == std::string::npos)
            return false;

        std::istringstream header_stream(data.substr(0, header_end));
        std::string request_line;
        if (!std::getline(header_stream, request_line))
            return false;
        if (!request_line.empty() && request_line.back() == '\r')
            request_line.pop_back();

        std::istringstream request_line_stream(request_line);
        if (!(request_line_stream >> request.method >> request.target))
            return false;

        const size_t query_pos = request.target.find('?');
        if (query_pos == std::string::npos) {
            request.path = request.target;
        } else {
            request.path = request.target.substr(0, query_pos);
            request.query = request.target.substr(query_pos + 1);
        }

        std::string line;
        while (std::getline(header_stream, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            const size_t colon = line.find(':');
            if (colon == std::string::npos)
                continue;
            request.headers[LowerCopy(Trim(line.substr(0, colon)))] =
                Trim(line.substr(colon + 1));
        }

        size_t content_length = 0;
        const std::string length_header = request.Header("Content-Length");
        if (!length_header.empty()) {
            content_length = static_cast<size_t>(
                std::strtoull(length_header.c_str(), nullptr, 10));
        }
        if (content_length > 64 * 1024 * 1024)
            return false;

        const size_t body_begin = header_end + 4;
        while (data.size() < body_begin + content_length) {
            const int received =
                ReceiveData(socket, ssl, buffer, sizeof(buffer));
            if (received <= 0)
                break;
            data.append(buffer, static_cast<size_t>(received));
        }

        if (data.size() >= body_begin) {
            const size_t available = data.size() - body_begin;
            request.body = data.substr(
                body_begin, std::min(content_length, available));
        }
        return true;
    }

    SocketType listen_socket_ = kInvalidSocket;
    std::thread accept_thread_;
    std::vector<std::thread> connection_threads_;
    std::mutex connection_mutex_;

    std::mutex socket_mutex_;
    std::vector<SocketType> active_sockets_;

    mutable std::mutex route_mutex_;
    std::map<std::string, HttpRequestHandler> routes_;

    mutable std::mutex request_mutex_;
    std::vector<HttpRequest> requests_;

    std::mutex gate_mutex_;
    std::vector<std::shared_ptr<RequestGate>> gates_;

    std::atomic<bool> stopping_{true};
    std::atomic<bool> running_{false};
    int port_ = 0;
    bool tls_ = false;
    SSL_CTX* ssl_context_ = nullptr;
    TestCertificate certificate_;
#ifdef _WIN32
    bool wsa_started_ = false;
#endif
};

TestHttpServer::TestHttpServer()
    : impl_(std::make_unique<Impl>()) {
}

TestHttpServer::~TestHttpServer() {
    Stop();
}

bool TestHttpServer::Start(int port) {
    return impl_->Start(port);
}

bool TestHttpServer::StartHttps(int port) {
    return impl_->StartHttps(port);
}

void TestHttpServer::Stop() {
    impl_->Stop();
}

bool TestHttpServer::valid() const {
    return impl_->valid();
}

bool TestHttpServer::tls() const {
    return impl_->tls();
}

int TestHttpServer::port() const {
    return impl_->port();
}

const std::string& TestHttpServer::certificate_pem() const {
    return impl_->certificate_pem();
}

std::string TestHttpServer::base_url() const {
    return (tls() ? "https://127.0.0.1:" : "http://127.0.0.1:") +
           std::to_string(port());
}

std::string TestHttpServer::url(const std::string& path) const {
    return base_url() + path;
}

void TestHttpServer::On(const std::string& path,
                        HttpRequestHandler handler) {
    impl_->On(path, std::move(handler));
}

void TestHttpServer::RemoveRoute(const std::string& path) {
    impl_->RemoveRoute(path);
}

std::vector<HttpRequest> TestHttpServer::requests() const {
    return impl_->requests();
}

void TestHttpServer::ClearRequests() {
    impl_->ClearRequests();
}

std::shared_ptr<RequestGate> TestHttpServer::CreateGate() {
    return impl_->CreateGate();
}

void TestHttpServer::ReleaseAllGates() {
    impl_->ReleaseAllGates();
}

void InstallDefaultRoutes(TestHttpServer& server) {
    server.On("/ok", [](const HttpRequest&) {
        auto response = HttpResponse::Ok("hello-world");
        response.headers["X-Test"] = "present";
        return response;
    });

    server.On("/echo-header", [](const HttpRequest& request) {
        return HttpResponse::Ok(request.Header("X-Custom-Header"));
    });

    server.On("/post", [](const HttpRequest& request) {
        auto response = HttpResponse::Ok(request.body);
        response.headers["X-Request-Header"] =
            request.Header("X-Custom-Header");
        return response;
    });

    server.On("/slow", [](const HttpRequest&) {
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        return HttpResponse::Ok("slow-response");
    });

    server.On("/redirect", [](const HttpRequest&) {
        return HttpResponse::Redirect("/ok");
    });

    server.On("/status", [](const HttpRequest&) {
        return HttpResponse::Status(404, "missing");
    });

    server.On("/close", [](const HttpRequest&) {
        return HttpResponse::CloseWithoutResponse();
    });
}

} // namespace test_support
