//
// Session Manager Factory Implementation
// Phase 3 of libnetclient migration
//

#include "simple_http_client/session_manager.h"
#include "simple_http_client/curl_network_session_manager_uv.h"

#include "http_task_runner.h"

#include <mutex>
#include <utility>

namespace net {

class SessionManagerAdapter : public ISessionManager {
public:
    explicit SessionManagerAdapter(std::shared_ptr<void> message_loop)
        : message_loop_(std::move(message_loop)), initialized_(false) {
        // The opaque token is intentionally not interpreted. Existing
        // callers may pass a pump, a uv_loop_t*, or a dummy shared_ptr<int>.
    }

    ~SessionManagerAdapter() override {
        Shutdown();
    }

    void AddSession(std::shared_ptr<CurlNetworkSession> session) override {
        if (!session)
            return;
        if (!IsInitialized())
            Initialize();

        std::shared_ptr<CurlNetworkSessionManager> manager;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            manager = manager_;
        }
        if (manager)
            manager->AddSession(session);
    }

    void RemoveSession(CurlNetworkSession* session) override {
        std::shared_ptr<CurlNetworkSessionManager> manager;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            manager = manager_;
        }
        if (manager && session)
            manager->RemoveSession(session);
    }

    int GetRunningSessionCount() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return manager_ ? manager_->still_running() : 0;
    }

    void Initialize() override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (initialized_)
            return;

        auto runner = std::make_shared<HttpTaskRunner>();
        if (!runner->Start())
            return;

        auto manager = std::make_shared<CurlNetworkSessionManager>(runner);
        if (!manager->Initialize()) {
            runner->StopAndJoin();
            return;
        }

        runner_ = std::move(runner);
        manager_ = std::move(manager);
        initialized_ = true;
    }

    void Shutdown() override {
        std::shared_ptr<CurlNetworkSessionManager> manager;
        std::shared_ptr<HttpTaskRunner> runner;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!initialized_ && !manager_ && !runner_)
                return;
            manager = std::move(manager_);
            runner = std::move(runner_);
            manager_.reset();
            runner_.reset();
            initialized_ = false;
        }

        if (manager)
            manager->Shutdown();
        if (runner) {
            if (runner->BelongsToCurrentThread())
                runner->BeginShutdown();
            else
                runner->StopAndJoin();
        }
    }

    bool IsInitialized() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return initialized_;
    }

private:
    std::shared_ptr<void> message_loop_;
    std::shared_ptr<HttpTaskRunner> runner_;
    std::shared_ptr<CurlNetworkSessionManager> manager_;
    mutable std::mutex mutex_;
    bool initialized_;
};

std::shared_ptr<ISessionManager> CreateSessionManager(
    const std::shared_ptr<void>& message_loop) {
    return std::make_shared<SessionManagerAdapter>(message_loop);
}

} // namespace net
