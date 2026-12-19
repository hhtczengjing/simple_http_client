#include "http_trans_thread.h"

#include "simple_http_client/curl_network_session_manager_uv.h"
#include "http_callback_dispatcher.h"
#include "http_task_runner.h"

namespace net {

HttpTransThread& HttpTransThread::GetInstance() {
    static HttpTransThread instance;
    return instance;
}

HttpTransThread::HttpTransThread() = default;

HttpTransThread::~HttpTransThread() {
    Stop();
}

bool HttpTransThread::Start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (manager_)
        return true;

    auto runner = std::make_shared<HttpTaskRunner>();
    if (!runner->Start())
        return false;

    auto manager = std::make_shared<CurlNetworkSessionManager>(runner);
    if (!manager->Initialize()) {
        runner->StopAndJoin();
        return false;
    }

    runner_ = std::move(runner);
    manager_ = std::move(manager);
    callback_dispatcher_ = std::make_shared<HttpCallbackDispatcher>();
    return true;
}

void HttpTransThread::Stop() {
    std::shared_ptr<CurlNetworkSessionManager> manager;
    std::shared_ptr<HttpTaskRunner> runner;
    std::shared_ptr<HttpCallbackDispatcher> callback_dispatcher;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        manager = std::move(manager_);
        runner = std::move(runner_);
        manager_.reset();
        runner_.reset();
    }

    if (manager)
        manager->Shutdown();
    if (runner) {
        if (runner->BelongsToCurrentThread())
            runner->BeginShutdown();
        else
            runner->StopAndJoin();
    }

    // Keep the dispatcher available while the manager is canceling active
    // requests, then drain and stop it after the HTTP loop is done.
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callback_dispatcher = std::move(callback_dispatcher_);
        callback_dispatcher_.reset();
    }
    if (callback_dispatcher)
        callback_dispatcher->Stop();
}

bool HttpTransThread::AddSession(
    const std::shared_ptr<CurlNetworkSession>& session) {
    if (!session || !Start())
        return false;

    std::shared_ptr<CurlNetworkSessionManager> manager;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        manager = manager_;
    }
    if (!manager)
        return false;
    manager->AddSession(session);
    return true;
}

void HttpTransThread::RemoveSession(
    const std::shared_ptr<CurlNetworkSession>& session) {
    if (!session)
        return;

    std::shared_ptr<CurlNetworkSessionManager> manager;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        manager = manager_;
    }
    if (manager)
        manager->RemoveSession(session);
}

std::shared_ptr<HttpTaskRunner> HttpTransThread::runner() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return runner_;
}

std::shared_ptr<HttpCallbackDispatcher>
HttpTransThread::callback_dispatcher() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return callback_dispatcher_;
}

} // namespace net
