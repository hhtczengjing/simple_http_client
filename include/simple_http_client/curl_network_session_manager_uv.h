// Copyright (c) 2013, NetEase Inc. All rights reserved.
//
// wrt(guangguang)
// 2014/1/27
//
// Curl network session manager for Windows & Posix platforms based on libuv
// The manager MUST run on the owning HTTP loop thread.

#ifndef NET_CURL_CURL_NETWORK_SESSION_MANAGER_UV_H_
#define NET_CURL_CURL_NETWORK_SESSION_MANAGER_UV_H_

#include <atomic>
#include <cstdint>
#include <future>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <unordered_set>

#include <curl/curl.h>

#include "curl_network_session.h"
#include "libuv_message_loop.h"

namespace net
{

class HttpTaskRunner;

// Simple callback flag replacement for nbase::WeakCallbackFlag.
class WeakCallbackFlag {
public:
    WeakCallbackFlag() : valid_(std::make_shared<bool>(true)) {}
    bool IsValid() const { return *valid_; }
    void Invalidate() { *valid_ = false; }
private:
    std::shared_ptr<bool> valid_;
};

typedef std::shared_ptr<CurlNetworkSession> SessionScopedRefPtr;

class CurlNetworkSessionManager
    : public std::enable_shared_from_this<CurlNetworkSessionManager>
{
public:
    explicit CurlNetworkSessionManager(const std::shared_ptr<void>& message_loop);
    explicit CurlNetworkSessionManager(std::shared_ptr<HttpTaskRunner> runner);
    virtual ~CurlNetworkSessionManager();

    // Initializes curl_multi. Safe to call from any thread; calls from the
    // loop thread execute synchronously, other callers block until the loop
    // has completed initialization.
    bool Initialize();

    // Once a session is added to the manager, its ownership is shared with
    // the manager until finalization.
    void AddSession(const SessionScopedRefPtr &session);
    void RemoveSession(CurlNetworkSession *session);
    void RemoveSession(const SessionScopedRefPtr &session);

    // Starts shutdown. Off-loop callers block until all easy handles and
    // watchers are gone. On-loop callers return immediately and must not
    // destroy the manager until the close handshake finishes.
    void Shutdown();

    int still_running() const {
        return still_running_.load(std::memory_order_acquire);
    }

    bool initialized() const {
        return ready_.load(std::memory_order_acquire);
    }

private:
    struct CurlWatcher;

    static int CurlSocketEventCB(CURL *e,
                                 curl_socket_t s,
                                 int action,
                                 void *userp,
                                 void *sockp);
    static void CurlTimerCB(CURLM *multi, long timeout_ms, void *userp);

    void DoInit();
    bool InitializeOnLoop();
    void DoAddSession(const SessionScopedRefPtr &session);
    void DoRemoveSession(const SessionScopedRefPtr &session);

    void StartNextSession();
    void DoStartNextSession();
    void ScheduleFinalization(const SessionScopedRefPtr& session,
                              CURLcode result);
    void FinalizeSessionOnLoop(const SessionScopedRefPtr& session,
                               CURLcode result);
    void FailSessionWithoutHandle(const SessionScopedRefPtr& session,
                                  CURLcode result);

    void CheckMultiRunningStatus();
    void PerformMultiSocketAction(const SessionScopedRefPtr& session,
                                  curl_socket_t socket,
                                  int action);
    void PerformTimeoutAction();
    void SetTimeout(long timeout_ms);
    void OnTimeout();

    void OnSocketEvent(const SessionScopedRefPtr& session,
                       curl_socket_t socket,
                       long events,
                       long error);

    void OnWatcherDestroyed(CurlWatcher* watcher);
    void BeginShutdownOnLoop();
    void FinishShutdownIfDrained();
    void FinishShutdownOnLoop();

    void ConfigureSession(CURL *easy_handle, CurlNetworkSession *session);

    std::shared_ptr<HttpTaskRunner> runner_;
    std::unique_ptr<LibuvMessagePump> pump_;
    bool owns_runner_ = false;

    bool initialized_ = false;
    std::atomic<bool> ready_{false};
    std::atomic<int> still_running_{0};
    CURLM *multi_handle_ = nullptr;

    uint64_t curl_timer_generation_ = 0;
    uint64_t curl_timer_id_ = 0;

    // Active sessions are in sessions_; queued sessions are in
    // pending_sessions_. finalizing_ prevents duplicate terminal handling.
    std::set<SessionScopedRefPtr> sessions_;
    std::list<SessionScopedRefPtr> pending_sessions_;
    std::unordered_set<CurlNetworkSession*> finalizing_;
    std::unordered_set<CurlWatcher*> watchers_;

    bool shutting_down_ = false;
    bool shutdown_complete_ = false;
    std::promise<void> shutdown_promise_;
    std::shared_future<void> shutdown_future_;

    CurlNetworkSessionManager(const CurlNetworkSessionManager&) = delete;
    CurlNetworkSessionManager& operator=(const CurlNetworkSessionManager&) = delete;
};

} // namespace net

#endif // NET_CURL_CURL_NETWORK_SESSION_MANAGER_UV_H_
