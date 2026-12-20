// Copyright (c) 2013, NetEase Inc. All rights reserved.
//
// wrt(guangguang)
// 2014/1/27
//
// Curl network session manager for Windows & Posix platforms based on libuv

#include "simple_http_client/curl_network_session_manager_uv.h"

#include "http_task_runner.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <utility>

namespace net
{

const size_t kMaxSessions = 64;

struct CurlNetworkSessionManager::CurlWatcher
    : public LibuvMessagePump::Watcher
{
    CurlWatcher(CurlNetworkSessionManager* manager, curl_socket_t socket)
        : LibuvMessagePump::Watcher(static_cast<int>(socket), true),
          manager_(manager),
          manager_ref_(manager->shared_from_this()),
          socket_(socket)
    {
    }

    void OnNotification(int fd, LibuvMessagePump::Event events,
                        bool error) override
    {
        (void)fd;
        if (manager_ != nullptr) {
            // A socket may belong to an internal libcurl easy handle, so
            // there is not always an application session to pass here. The
            // multi handle resolves the affected transfer itself.
            manager_->OnSocketEvent(nullptr, socket_,
                                    static_cast<long>(events), error ? 1 : 0);
        }
    }

    void OnBeingDestroyed() override
    {
        if (manager_ != nullptr)
            manager_->OnWatcherDestroyed(this);
        // Break the manager <-> watcher reference cycle after the callback.
        manager_ref_.reset();
    }

    CurlNetworkSessionManager* manager_;
    std::shared_ptr<CurlNetworkSessionManager> manager_ref_;
    curl_socket_t socket_;
};

CurlNetworkSessionManager::CurlNetworkSessionManager(
    const std::shared_ptr<void>& message_loop)
    : CurlNetworkSessionManager(std::make_shared<HttpTaskRunner>())
{
    (void)message_loop;
    owns_runner_ = true;
    runner_->Start();
}

CurlNetworkSessionManager::CurlNetworkSessionManager(
    std::shared_ptr<HttpTaskRunner> runner)
    : runner_(std::move(runner)),
      pump_(std::unique_ptr<LibuvMessagePump>(new LibuvMessagePump(runner_))),
      shutdown_future_(shutdown_promise_.get_future().share())
{
}

CurlNetworkSessionManager::~CurlNetworkSessionManager()
{
    if (!shutdown_complete_ && runner_ && !runner_->shutting_down()) {
        if (runner_->BelongsToCurrentThread()) {
            BeginShutdownOnLoop();
        } else {
            Shutdown();
        }
    }
    if (owns_runner_ && runner_)
        runner_->StopAndJoin();
}

bool CurlNetworkSessionManager::Initialize()
{
    if (ready_.load(std::memory_order_acquire))
        return true;
    if (!runner_)
        return false;

    if (runner_->BelongsToCurrentThread())
        return InitializeOnLoop();

    std::promise<bool> result;
    auto future = result.get_future();
    if (!runner_->PostTask([this, &result]() {
            const bool ok = InitializeOnLoop();
            result.set_value(ok);
        })) {
        return false;
    }
    return future.get();
}

bool CurlNetworkSessionManager::InitializeOnLoop()
{
    if (multi_handle_ != nullptr) {
        initialized_ = true;
        ready_.store(true, std::memory_order_release);
        return true;
    }
    if (shutting_down_ || !runner_ || runner_->loop() == nullptr)
        return false;

    multi_handle_ = curl_multi_init();
    if (multi_handle_ == nullptr) {
        initialized_ = false;
        ready_.store(false, std::memory_order_release);
        return false;
    }

    curl_multi_setopt(multi_handle_, CURLMOPT_SOCKETFUNCTION,
                      &CurlSocketEventCB);
    curl_multi_setopt(multi_handle_, CURLMOPT_SOCKETDATA, this);
    curl_multi_setopt(multi_handle_, CURLMOPT_TIMERFUNCTION,
                      &CurlTimerCB);
    curl_multi_setopt(multi_handle_, CURLMOPT_TIMERDATA, this);
    curl_multi_setopt(multi_handle_, CURLMOPT_MAX_TOTAL_CONNECTIONS,
                      static_cast<long>(kMaxSessions - 1));

    initialized_ = true;
    ready_.store(true, std::memory_order_release);
    return true;
}

void CurlNetworkSessionManager::DoInit()
{
    InitializeOnLoop();
}

void CurlNetworkSessionManager::ConfigureSession(
    CURL *easy_handle, CurlNetworkSession *session)
{
    curl_easy_setopt(easy_handle, CURLOPT_VERBOSE, 0L);
    curl_easy_setopt(easy_handle, CURLOPT_PRIVATE, session);
}

void CurlNetworkSessionManager::AddSession(
    const SessionScopedRefPtr &session)
{
    if (!session || shutting_down_)
        return;

    if (!ready_.load(std::memory_order_acquire) && !Initialize()) {
        // GCOVR_EXCL_START: manager initialization failure requires curl/uv fault injection.
        if (runner_ && runner_->BelongsToCurrentThread()) {
            FailSessionWithoutHandle(session, CURLE_FAILED_INIT);
        } else if (runner_) {
            runner_->PostTask([this, session]() {
                FailSessionWithoutHandle(session, CURLE_FAILED_INIT);
            });
        }
        return;
        // GCOVR_EXCL_STOP
    }

    if (runner_->BelongsToCurrentThread()) {
        DoAddSession(session);
    } else {
        runner_->PostTask([this, session]() { DoAddSession(session); });
    }
}

void CurlNetworkSessionManager::FailSessionWithoutHandle(
    const SessionScopedRefPtr& session, CURLcode result)
{
    if (!session || session->easy_handle_ != nullptr)
        return;

    session->result_ = result;
    session->transfer_done_ = true;
    try {
        session->OnError();
        session->OnEasyHandleDestroyed();
    } catch (...) {
    }
}

void CurlNetworkSessionManager::DoAddSession(
    const SessionScopedRefPtr &session)
{
    if (!session || !multi_handle_ || shutting_down_)
        return;

    if (!session->CreateCurlEasyHandle()) {
        session->result_ = CURLE_FAILED_INIT;
        try {
            session->OnError();
        } catch (...) {
        }
        if (session->easy_handle_ != nullptr) {
            session->DestroyCurlEasyHandle();
        } else {
            FailSessionWithoutHandle(session, CURLE_FAILED_INIT);
        }
        return;
    }

    ConfigureSession(session->easy_handle_, session.get());
    session->transfer_done_ = false;
    pending_sessions_.push_back(session);
    session->OnRegistered();
    StartNextSession();
}

void CurlNetworkSessionManager::RemoveSession(
    CurlNetworkSession *session)
{
    if (session == nullptr)
        return;
    try {
        RemoveSession(session->shared_from_this());
    } catch (const std::bad_weak_ptr&) {
        // The session must be owned by shared_ptr while managed.
    }
}

void CurlNetworkSessionManager::RemoveSession(
    const SessionScopedRefPtr &session)
{
    if (!session || shutting_down_)
        return;

    if (runner_->BelongsToCurrentThread()) {
        DoRemoveSession(session);
    } else {
        runner_->PostTask([this, session]() { DoRemoveSession(session); });
    }
}

void CurlNetworkSessionManager::DoRemoveSession(
    const SessionScopedRefPtr &session)
{
    if (!session || shutting_down_)
        return;

    if (finalizing_.count(session.get()) != 0)
        return;

    bool found = false;
    for (const auto& pending : pending_sessions_) {
        if (pending == session) {
            found = true;
            break;
        }
    }
    if (sessions_.find(session) != sessions_.end())
        found = true;

    if (found)
        ScheduleFinalization(session, CURLE_ABORTED_BY_CALLBACK);
}

void CurlNetworkSessionManager::StartNextSession()
{
    if (shutting_down_)
        return;
    if (runner_->BelongsToCurrentThread()) {
        DoStartNextSession();
    } else {
        runner_->PostTask([this]() { DoStartNextSession(); });
    }
}

void CurlNetworkSessionManager::DoStartNextSession()
{
    if (shutting_down_ || multi_handle_ == nullptr)
        return;
    if (sessions_.size() >= kMaxSessions - 1)
        return;
    if (pending_sessions_.empty())
        return;

    SessionScopedRefPtr session = pending_sessions_.front();
    pending_sessions_.pop_front();
    sessions_.insert(session);

    const CURLMcode rc = curl_multi_add_handle(multi_handle_,
                                               session->easy_handle_);
    if (rc != CURLM_OK) {
        // GCOVR_EXCL_START: requires curl_multi_add_handle failure injection.
        std::cerr << "ERROR: curl_multi_add_handle failed: "
                  << static_cast<int>(rc) << "\n";
        ScheduleFinalization(session, CURLE_FAILED_INIT);
        return;
        // GCOVR_EXCL_STOP
    }
}

void CurlNetworkSessionManager::ScheduleFinalization(
    const SessionScopedRefPtr& session, CURLcode result)
{
    if (!session)
        return;

    if (!finalizing_.insert(session.get()).second)
        return;

    session->result_ = result;
    session->transfer_done_ = true;

    // During shutdown we are already outside the libcurl callback stack and
    // can finalize immediately. Normal completion is always posted so that
    // easy-handle cleanup happens after curl_multi_info_read() and the current
    // socket/timer call have unwound.
    if (shutting_down_ && runner_->BelongsToCurrentThread()) {
        FinalizeSessionOnLoop(session, result);
        return;
    }

    auto finalize = [this, session, result]() {
        FinalizeSessionOnLoop(session, result);
    };
    if (runner_->BelongsToCurrentThread()) {
        runner_->PostTask(finalize);
    } else if (!runner_->PostTask(finalize)) {
        finalize();
    }
}

void CurlNetworkSessionManager::FinalizeSessionOnLoop(
    const SessionScopedRefPtr& session, CURLcode result)
{
    if (!session)
        return;

    bool found = false;

    for (auto it = pending_sessions_.begin(); it != pending_sessions_.end(); ++it) {
        if (*it == session) {
            pending_sessions_.erase(it);
            found = true;
            break;
        }
    }

    auto active_it = sessions_.find(session);
    if (active_it != sessions_.end()) {
        found = true;
        if (multi_handle_ != nullptr && session->easy_handle_ != nullptr)
            curl_multi_remove_handle(multi_handle_, session->easy_handle_);
        sessions_.erase(active_it);
    }

    if (!found && session->easy_handle_ == nullptr) {
        finalizing_.erase(session.get());
        return;
    }

    try {
        if (result == CURLE_OK)
            session->OnTransferDone();
        else
            session->OnError();
    } catch (...) {
    }

    if (session->easy_handle_ != nullptr) {
        session->DestroyCurlEasyHandle();
    }

    finalizing_.erase(session.get());

    if (!shutting_down_)
        StartNextSession();
    else
        FinishShutdownIfDrained();
}

int CurlNetworkSessionManager::CurlSocketEventCB(
    CURL *e, curl_socket_t s, int action, void *userp, void *sockp)
{
    (void)e; // May be an internal libcurl easy handle; see CURLMOPT_SOCKETFUNCTION.
    auto* manager = static_cast<CurlNetworkSessionManager *>(userp);
    if (manager == nullptr)
        return 0;

    if (action == CURL_POLL_REMOVE) {
        if (sockp != nullptr) {
            auto* watcher = static_cast<CurlWatcher *>(sockp);
            watcher->CloseAndAutoRelease();
        }
        if (manager->multi_handle_ != nullptr)
            curl_multi_assign(manager->multi_handle_, s, nullptr);
        return 0;
    }

    if (manager->shutting_down_)
        return 0;

    LibuvMessagePump::Event events = LibuvMessagePump::NONE;
    switch (action) {
    case CURL_POLL_IN:
        events = LibuvMessagePump::READ;
        break;
    case CURL_POLL_OUT:
        events = LibuvMessagePump::WRITE;
        break;
    case CURL_POLL_INOUT:
        events = LibuvMessagePump::READ_WRITE;
        break;
    default:
        return 0;
    }

    CurlWatcher* watcher = static_cast<CurlWatcher *>(sockp);
    if (watcher == nullptr) {
        watcher = new CurlWatcher(manager, s);
        manager->watchers_.insert(watcher);
        curl_multi_assign(manager->multi_handle_, s, watcher);
    }

    if (!manager->pump_->WatchFileDescriptor(watcher, events)) {
        watcher->CloseAndAutoRelease();
        curl_multi_assign(manager->multi_handle_, s, nullptr);
    }
    return 0;
}

void CurlNetworkSessionManager::OnSocketEvent(
    const SessionScopedRefPtr& session, curl_socket_t socket,
    long events, long error)
{
    (void)session; // Socket events are resolved by the multi handle.
    if (shutting_down_)
        return;

    int action = 0;
    if (error != 0) {
        action = CURL_CSELECT_ERR;
    } else {
        if (events & LibuvMessagePump::READ)
            action |= CURL_CSELECT_IN;
        if (events & LibuvMessagePump::WRITE)
            action |= CURL_CSELECT_OUT;
    }
    PerformMultiSocketAction(nullptr, socket, action);
}

void CurlNetworkSessionManager::PerformMultiSocketAction(
    const SessionScopedRefPtr& session, curl_socket_t socket, int action)
{
    if (!multi_handle_ || shutting_down_)
        return;

    int running = 0;
    const CURLMcode rc = curl_multi_socket_action(multi_handle_, socket,
                                                  action, &running);
    still_running_.store(running, std::memory_order_release);
    CheckMultiRunningStatus();

    if (rc != CURLM_OK && rc != CURLM_CALL_MULTI_PERFORM) {
        // GCOVR_EXCL_START: requires curl_multi_socket_action failure injection.
        std::cerr << "ERROR: curl_multi_socket_action failed: "
                  << static_cast<int>(rc) << "\n";
        if (session) {
            ScheduleFinalization(session, CURLE_FAILED_INIT);
        } else {
            const auto active = sessions_;
            for (const auto& entry : active)
                ScheduleFinalization(entry, CURLE_FAILED_INIT);
        }
        // GCOVR_EXCL_STOP
    }
}

void CurlNetworkSessionManager::CheckMultiRunningStatus()
{
    if (multi_handle_ == nullptr)
        return;

    int messages_left = 0;
    for (;;) {
        CURLMsg* msg = curl_multi_info_read(multi_handle_, &messages_left);
        if (msg == nullptr)
            break;
        if (msg->msg != CURLMSG_DONE)
            continue;

        CurlNetworkSession* finished = nullptr;
        curl_easy_getinfo(msg->easy_handle, CURLINFO_PRIVATE, &finished);
        if (finished == nullptr)
            continue;

        for (const auto& session : sessions_) {
            if (session.get() == finished) {
                ScheduleFinalization(session, msg->data.result);
                break;
            }
        }
    }
}

void CurlNetworkSessionManager::CurlTimerCB(
    CURLM *multi, long timeout_ms, void *userp)
{
    (void)multi;
    auto* manager = static_cast<CurlNetworkSessionManager *>(userp);
    if (manager != nullptr)
        manager->SetTimeout(timeout_ms);
}

void CurlNetworkSessionManager::SetTimeout(long timeout_ms)
{
    if (shutting_down_ || !runner_)
        return;

    ++curl_timer_generation_;
    if (curl_timer_id_ != 0) {
        runner_->CancelTimer(curl_timer_id_);
        curl_timer_id_ = 0;
    }

    // curl uses -1 to delete the current timer.
    if (timeout_ms < 0 || multi_handle_ == nullptr)
        return;

    const uint64_t generation = curl_timer_generation_;
    curl_timer_id_ = runner_->PostDelayedTask(
        std::chrono::milliseconds(timeout_ms), [this, generation]() {
            if (generation != curl_timer_generation_ || shutting_down_)
                return;
            curl_timer_id_ = 0;
            OnTimeout();
        });
}

void CurlNetworkSessionManager::OnTimeout()
{
    if (!shutting_down_)
        PerformTimeoutAction();
}

void CurlNetworkSessionManager::PerformTimeoutAction()
{
    if (!multi_handle_ || shutting_down_)
        return;

    int running = 0;
    const CURLMcode rc = curl_multi_socket_action(
        multi_handle_, CURL_SOCKET_TIMEOUT, 0, &running);
    still_running_.store(running, std::memory_order_release);

    if (rc != CURLM_OK) {
        // GCOVR_EXCL_START: requires curl_multi_socket_action failure injection.
        std::cerr << "ERROR: timeout action failed: "
                  << static_cast<int>(rc) << "\n";
        return;
        // GCOVR_EXCL_STOP
    }
    CheckMultiRunningStatus();
}

void CurlNetworkSessionManager::OnWatcherDestroyed(CurlWatcher* watcher)
{
    watchers_.erase(watcher);
    if (shutting_down_)
        FinishShutdownIfDrained();
}

void CurlNetworkSessionManager::Shutdown()
{
    if (shutdown_complete_)
        return;

    if (runner_->BelongsToCurrentThread()) {
        BeginShutdownOnLoop();
        return;
    }

    if (!runner_->PostTask([this]() { BeginShutdownOnLoop(); }))
        return;
    shutdown_future_.wait();
}

void CurlNetworkSessionManager::BeginShutdownOnLoop()
{
    if (shutdown_complete_)
        return;
    if (shutting_down_) {
        FinishShutdownIfDrained();
        return;
    }

    shutting_down_ = true;
    ++curl_timer_generation_;
    if (curl_timer_id_ != 0 && runner_) {
        runner_->CancelTimer(curl_timer_id_);
        curl_timer_id_ = 0;
    }

    const auto pending = pending_sessions_;
    const auto active = sessions_;
    for (const auto& session : pending)
        ScheduleFinalization(session, CURLE_ABORTED_BY_CALLBACK);
    for (const auto& session : active)
        ScheduleFinalization(session, CURLE_ABORTED_BY_CALLBACK);

    pending_sessions_.clear();
    sessions_.clear();
    FinishShutdownIfDrained();
}

void CurlNetworkSessionManager::FinishShutdownIfDrained()
{
    if (!shutting_down_ || shutdown_complete_)
        return;
    if (!pending_sessions_.empty() || !sessions_.empty() ||
        !finalizing_.empty() || !watchers_.empty()) {
        return;
    }
    FinishShutdownOnLoop();
}

void CurlNetworkSessionManager::FinishShutdownOnLoop()
{
    if (shutdown_complete_)
        return;

    if (multi_handle_ != nullptr) {
        // Prevent cached-connection cleanup from calling back into a manager
        // that is being destroyed.
        curl_multi_setopt(multi_handle_, CURLMOPT_SOCKETFUNCTION, nullptr);
        curl_multi_setopt(multi_handle_, CURLMOPT_SOCKETDATA, nullptr);
        curl_multi_setopt(multi_handle_, CURLMOPT_TIMERFUNCTION, nullptr);
        curl_multi_setopt(multi_handle_, CURLMOPT_TIMERDATA, nullptr);
        curl_multi_cleanup(multi_handle_);
        multi_handle_ = nullptr;
    }

    initialized_ = false;
    ready_.store(false, std::memory_order_release);
    still_running_.store(0, std::memory_order_release);
    shutdown_complete_ = true;
    shutdown_promise_.set_value();
}

} // namespace net
