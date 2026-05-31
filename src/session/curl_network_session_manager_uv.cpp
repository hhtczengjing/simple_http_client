// Copyright (c) 2013, NetEase Inc. All rights reserved.
//
// wrt(guangguang)
// 2014/1/27
//
// Curl network session manager for Windows & Posix platforms based on libuv
// The manager MUST running on a UvMessageLoop based thread

#include "simple_http_client/curl_network_session_manager_uv.h"
#include "simple_http_client/libuv_message_loop.h"
#include <algorithm>
#include <iostream>

// Simple logging macros to replace nbase logging
#define LOG_ERR(msg) std::cerr << "ERROR: " << msg
#define LOG_WAR(msg) std::cerr << "WARN: " << msg
#define LOG_INFO(msg) std::cout << "INFO: " << msg
#define LOG_DEB(msg) std::cout << "DEBUG: " << msg



namespace net
{

// Define WSA_MAXIMUM_WAIT_EVENTS if not available on this platform
#ifndef WSA_MAXIMUM_WAIT_EVENTS
const size_t kMaxSockets = 64;  // Default max sockets for non-Windows platforms
#else
const size_t kMaxSockets = WSA_MAXIMUM_WAIT_EVENTS;
#endif
const long kDefaultTimeout = 1000;

struct CurlNetworkSessionManager::CurlWatcher :
	public net::LibuvMessagePump::Watcher
{
	CurlWatcher(CurlNetworkSessionManager* manager,
				CurlNetworkSession *session,
				int socket)
				: net::LibuvMessagePump::Watcher(socket, true),
		  session_(session->shared_from_this()),
		  manager_(manager) {}

	void OnNotification(int fd, net::LibuvMessagePump::Event events, bool error)
	{
		manager_->OnSocketEvent(session_, fd, (long)events, error);
	}

	void OnBeingDestroyed()
	{
		if (--session_->num_active_watchers_ == 0) {
			manager_->DoCheckSessionOrRemoveSafely(session_);
		}
	}

	~CurlWatcher()
	{

	}
	SessionScopedRefPtr session_;
	CurlNetworkSessionManager *manager_;
};

CurlNetworkSessionManager::CurlNetworkSessionManager(
	const std::shared_ptr<void>& message_loop) : initialized_(false),
	still_running_(0), message_loop_(nullptr)
{
	//DCHECK(message_loop_ != nullptr);
	// Message loop not used in this simplified implementation
}

void CurlNetworkSessionManager::DoInit()
{
	// Ensure we are running on a UvMessageLoop
	//DCHECK(nbase::MessageLoop::current()->ToUvMessageLoop());

	// Multi-threading Issues:
	// The first basic rule is that you must never simultaneously share a
	// libcurl handle (be it easy or multi or whatever) between multiple
	// threads. Only use one handle in one thread at any time. You can pass the
	// handles around among threads, but you must never use a single handle from
	// more than one thread at any given time.
	// See below:
	// http://curl.haxx.se/libcurl/c/libcurl-tutorial.html

	multi_handle_ = curl_multi_init();
	if (multi_handle_ != nullptr) {
		curl_multi_setopt(multi_handle_,
						  CURLMOPT_SOCKETFUNCTION,
						  CurlSocketEventCB);
		curl_multi_setopt(multi_handle_, CURLMOPT_SOCKETDATA, this);
		curl_multi_setopt(multi_handle_, CURLMOPT_TIMERFUNCTION, CurlTimerCB);
		curl_multi_setopt(multi_handle_, CURLMOPT_TIMERDATA, this);
		//curl_multi_setopt(multi_handle_, CURLMOPT_PIPELINING, 0);
		curl_multi_setopt(multi_handle_,
						  CURLMOPT_MAX_TOTAL_CONNECTIONS,
						  kMaxSockets-1);
	}

	initialized_ = true;
}

CurlNetworkSessionManager::~CurlNetworkSessionManager()
{
	std::for_each(
		sessions_.begin(), sessions_.end(), [&](SessionScopedRefPtr session) {
		curl_multi_remove_handle(multi_handle_, session->easy_handle_);
		session->DestroyCurlEasyHandle();
	});
	sessions_.clear();
	if (multi_handle_ != nullptr) {
		curl_multi_cleanup(multi_handle_);
	}
}

void CurlNetworkSessionManager::ConfigureSession(
	CURL *easy_handle, CurlNetworkSession *session)
{	
#ifndef NDEBUG
	curl_easy_setopt(easy_handle, CURLOPT_VERBOSE, 1L);
#else
	curl_easy_setopt(easy_handle, CURLOPT_VERBOSE, 0L);
#endif
	curl_easy_setopt(easy_handle, CURLOPT_PRIVATE, session);
}

void CurlNetworkSessionManager::AddSession(const SessionScopedRefPtr &session)
{
	//	DCHECK(session);
	//	DCHECK(initialized_);
	//	DCHECK(message_loop_ != nullptr);

	if (!session || session->easy_handle_) {
		std::cerr << "WARNING: Session is NULL or already managed\n";
		return;
	}

	// Message loop not available in this implementation
	// Directly call DoAddSession instead
	DoAddSession(session);
}

void CurlNetworkSessionManager::DoAddSession(
	const SessionScopedRefPtr &session)
{
	//	DCHECK(message_loop_->BelongsToCurrentThread());
	//	DCHECK(session != nullptr);
	//	DCHECK(session->easy_handle_ == nullptr);

	if (session == nullptr || !multi_handle_)
		return;

	if (!session->CreateCurlEasyHandle()) {
		session->OnError();
		return;
	}

	// We will overwrite the following options even modified by the session
	ConfigureSession(session->easy_handle_, session.get());

	pending_sessions_.push_back(session);
	session->OnRegistered();

	StartNextSession();
}

void CurlNetworkSessionManager::StartNextSession()
{
	// Message loop not available in this implementation
	// Directly call DoStartNextSession instead
	DoStartNextSession();
}

void CurlNetworkSessionManager::DoStartNextSession()
{
	if (sessions_.size() >= kMaxSockets-1)
		return;

	if (pending_sessions_.empty())
		return;

	SessionScopedRefPtr session = *pending_sessions_.begin();
	sessions_.insert(session);
	pending_sessions_.erase(pending_sessions_.begin());

	CURLMcode rc = curl_multi_add_handle(multi_handle_, session->easy_handle_);

	if (CURLM_OK != rc) {
		LOG_ERR(L"Add easy handle failed{0}") << rc;
		DoRemoveSession(session.get());
		return;
	}

	// Note that the add_handle() will set a time-out to trigger
	// very soon so that the necessary socket_action() call will be called by
	// this app
}

void CurlNetworkSessionManager::RemoveSession(CurlNetworkSession *session)
{
	//	DCHECK(initialized_);
	//	DCHECK(message_loop_ != nullptr);

	// Message loop not available in this implementation
	// Directly call DoRemoveSession instead
	DoRemoveSession(session);
}

void CurlNetworkSessionManager::DoRemoveSession(CurlNetworkSession* session)
{
	//	DCHECK(initialized_);
	//	DCHECK(message_loop_->BelongsToCurrentThread());

	auto init_size = sessions_.size();
	for (auto iter = sessions_.begin(); iter != sessions_.end(); iter++)
	{
		if (iter->get() == session)
		{
			curl_multi_remove_handle(multi_handle_, session->easy_handle_);
			session->DestroyCurlEasyHandle();
			sessions_.erase(iter);
			break;
		}
	}

	StartNextSession();
}

void CurlNetworkSessionManager::CompleteSessionAndRemoveSoon(
	const SessionScopedRefPtr& session, CURLcode result)
{
	session->result_ = result;

	// Message loop not available in this implementation
	// Directly call DoCheckSessionOrRemoveSafely instead
	DoCheckSessionOrRemoveSafely(session);
}

void CurlNetworkSessionManager::DoCheckSessionOrRemoveSafely(const SessionScopedRefPtr& session)
{
	// Check and remove
	if (session->CanBeSafelyRemoved()) {
		if (session->result_ != CURLE_OK)
			session->OnError();
		else
			session->OnTransferDone();
		DoRemoveSession(session.get());
	}
}

int CurlNetworkSessionManager::CurlSocketEventCB(CURL *e,
												 curl_socket_t s,
												 int action,
												 void *userp,
												 void *sockp)
{
	CurlNetworkSessionManager *manager =
		reinterpret_cast<CurlNetworkSessionManager *>(userp);
	CurlNetworkSession *session = nullptr;
	if (CURLE_OK != curl_easy_getinfo(e, CURLINFO_PRIVATE, &session))
		return 0;

	//	DCHECK(manager);
	//	DCHECK(session);

	if (session == nullptr) {
		//		DCHECK(false);
		return 0;
	}

	//LOG_PRO(L"cURL action {0}, #0x{1}/{2}") << action << (long)session << s;
	
	net::LibuvMessagePump::Event events = net::LibuvMessagePump::NONE;
	switch (action) {
	case CURL_POLL_IN:
		events = net::LibuvMessagePump::READ;
		break;
	case CURL_POLL_OUT:
		events = net::LibuvMessagePump::WRITE;
		break;
	case CURL_POLL_INOUT:
		events = net::LibuvMessagePump::READ_WRITE;
		break;
	case CURL_POLL_REMOVE:
		if (sockp != nullptr){
			int response_code_;
			curl_easy_getinfo(e, CURLINFO_RESPONSE_CODE, &response_code_);
			//if (!(response_code_ < 399 && response_code_>300)) 
			if (response_code_ == 302 || response_code_ == 301){
				session->num_active_watchers_--;
			}
			else{
				session->result_ = (CURLcode)response_code_;
				CurlWatcher *watcher = reinterpret_cast<CurlWatcher *>(sockp);
				watcher->CloseAndAutoRelease();
				curl_multi_assign(manager->multi_handle_, s, nullptr);				
			}
		}
		break;
	}

	if (events != net::LibuvMessagePump::NONE) {
		CurlWatcher *watcher = nullptr;
		if (sockp == nullptr) {
			// A new socket is detected
			watcher = new CurlWatcher(manager, session, s);
			curl_multi_assign(manager->multi_handle_, s, watcher);
		} else {
			// The socket wants to change mode
			watcher = reinterpret_cast<CurlWatcher *>(sockp);
		}
		// Try to start watching or change mode
		if (net::UvMessageLoop::current()->WatchFileDescriptor(watcher,
																 events)) {
			if (sockp == nullptr)
				session->num_active_watchers_++;
		} else {
			// Failed remove
			watcher->CloseAndAutoRelease();
		}
	}

	return 0;
}

void CurlNetworkSessionManager::OnSocketEvent(
	const SessionScopedRefPtr& session, SOCKET socket, long events, long error)
{
	if (session == nullptr) {
		return;
	}

	//LOG_PRO(L"Event {0}, #0x{1}/{2}") << events << (long)session.get() << socket;

	int action = 0;
	if (error != 0)
		action = CURL_CSELECT_ERR;
	else {
		// FD_READ and FD_WRITE are Windows socket events
		// Use CURL event flags instead for cross-platform compatibility
		const int FD_READ = 1;
		const int FD_WRITE = 2;
		if (events & FD_READ)
			action |= CURL_CSELECT_IN;
		if (events & FD_WRITE)
			action |= CURL_CSELECT_OUT;
	}

	// When the events on a socket are unknown, pass 0 instead,
	// and libcurl will test the descriptor internally.
	PerformMultiSocketAction(session, socket, action);
}

void CurlNetworkSessionManager::PerformMultiSocketAction(
	const SessionScopedRefPtr& session, SOCKET socket, int action)
{
	CURLMcode rc = curl_multi_socket_action(multi_handle_,
											socket,
											action,
											&still_running_);

	CheckMultiRunningStatus();

	if (still_running_ <= 0) {
		// LOG_PRO: "The last transfer done, kill timeout"
		// Timeout callback not available in this implementation
	}

	if (rc != CURLM_OK && rc != CURLM_CALL_MULTI_PERFORM) {
		std::cerr << "ERROR: Multi action failed: " << rc << "\n";
		// We could not translate a CURLMcode to a CURLCode,
		// so we just use CURL_LAST
		CompleteSessionAndRemoveSoon(session, CURL_LAST);
		return;
	}
}

void CurlNetworkSessionManager::CurlTimerCB(CURLM *multi,
											long timeout_ms,
											void *userp)
{
	// LOG_PRO: "cURL set timeout: " << timeout_ms
	CurlNetworkSessionManager *manager =
		reinterpret_cast<CurlNetworkSessionManager *>(userp);
	//	DCHECK(manager);
	//	DCHECK(manager->multi_handle_ == multi);

	manager->SetTimeout(timeout_ms);
}

void CurlNetworkSessionManager::SetTimeout(long timeout_ms)
{
	// timeout_cb_weakflag not available in this implementation
	// http://curl.haxx.se/mail/lib-2009-09/0161.html
	if (timeout_ms == 0) {
		OnTimeout();
	} else {
		if (timeout_ms < 0)
			timeout_ms = kDefaultTimeout;
		// Message loop and weak callback not available
		// Timeout functionality not fully implemented
	}
}

void CurlNetworkSessionManager::OnTimeout()
{
	PerformTimeoutAction();
}

void CurlNetworkSessionManager::PerformTimeoutAction()
{
	CURLMcode rc = curl_multi_socket_action(multi_handle_,
											CURL_SOCKET_TIMEOUT,
											0,
											&still_running_);

	if (rc != CURLM_OK) {
		LOG_ERR(L"Timeout action failed: {0}") << rc;
		return;
	}

	CheckMultiRunningStatus();
}

void CurlNetworkSessionManager::CheckMultiRunningStatus()
{
	int msgs_left = 0;
	CURLMsg *msg = nullptr;
	while (msg = curl_multi_info_read(multi_handle_, &msgs_left)) {
		if (msg->msg == CURLMSG_DONE) {
			CurlNetworkSession *finished = nullptr;
			if (CURLE_OK != curl_easy_getinfo(msg->easy_handle,
											  CURLINFO_PRIVATE,
											  &finished)) {
				std::cerr << "ERROR: Read multi info failed\n";
				break;
			}
			if (finished != nullptr) {
				CURLcode code = msg->data.result; // Backup
				finished->result_ = code;
				if (code == CURLE_OK) {
					DoCheckSessionOrRemoveSafely(finished->shared_from_this());
					// LOG_PRO: "Session completed, still_running: " << still_running_
				} else {
					DoCheckSessionOrRemoveSafely(finished->shared_from_this());
					std::cerr << "ERROR: Session error code " << (int)code << ", still running: " << still_running_ << "\n";
				}
			}
		}
	}
}

} // namespace net
