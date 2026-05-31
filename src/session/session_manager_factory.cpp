//
// Session Manager Factory Implementation
// Phase 3 of libnetclient migration

#include "simple_http_client/session_manager.h"
#include "simple_http_client/curl_network_session_manager_uv.h"

#if defined(_WIN32)
#include "simple_http_client/curl_network_session_manager_win.h"
#endif

namespace net {

// Adapter class to implement ISessionManager using CurlNetworkSessionManager
class SessionManagerAdapter : public ISessionManager {
public:
    explicit SessionManagerAdapter(std::shared_ptr<void> message_loop)
        : message_loop_(message_loop), initialized_(false) {
    }

    virtual ~SessionManagerAdapter() {
        if (initialized_) {
            Shutdown();
        }
    }

    void AddSession(std::shared_ptr<CurlNetworkSession> session) override {
        if (!initialized_) {
            Initialize();
        }
        manager_->AddSession(session);
    }

    void RemoveSession(CurlNetworkSession* session) override {
        if (manager_) {
            manager_->RemoveSession(session);
        }
    }

    int GetRunningSessionCount() const override {
        if (manager_) {
            return manager_->still_running();
        }
        return 0;
    }

    void Initialize() override {
        if (initialized_) {
            return;
        }

        // Create the appropriate manager for the platform
#if defined(_WIN32)
        manager_ = std::make_shared<CurlNetworkSessionManager>(
            message_loop_.get());
#else
        // UV-based implementation for macOS, Linux, and other Unix platforms
        manager_ = std::make_shared<CurlNetworkSessionManager>(message_loop_);
#endif
        initialized_ = true;
    }

    void Shutdown() override {
        if (!initialized_) {
            return;
        }
        manager_.reset();
        initialized_ = false;
    }

    bool IsInitialized() const override {
        return initialized_;
    }

private:
    std::shared_ptr<void> message_loop_;
    std::shared_ptr<CurlNetworkSessionManager> manager_;
    bool initialized_;
};

// Factory function implementation
std::shared_ptr<ISessionManager> CreateSessionManager(
    const std::shared_ptr<void>& message_loop) {
    return std::make_shared<SessionManagerAdapter>(message_loop);
}

} // namespace net
