// Copyright (c) 2014, NetEase Inc. All rights reserved.
//
// wrt(guangguang)
// 2014/1/24
//
// IO message pump with libuv

#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif // To fix Warning C2894

#include "simple_http_client/libuv_message_loop.h"

#include <iostream>
#ifdef _WIN32
#include <process.h>
#endif

// Simple logging macros to replace nbase logging
#define LOG_ERR(msg) std::cerr << "ERROR: " << msg
#define LOG_WAR(msg) std::cerr << "WARN: " << msg
#define LOG_INFO(msg) std::cout << "INFO: " << msg
#define LOG_DEB(msg) std::cout << "DEBUG: " << msg

// MSVC compiler warning macros (simplified)
#define MSVC_PUSH_DISABLE_WARNING(x)
#define MSVC_POP_WARNING()

#undef _WINSOCKAPI_
#include <uv.h>

namespace net
{

static void OnUVAsync(uv_async_t* handle, int status)
{
	// Nothing to do
}

LibuvMessagePump::LibuvMessagePump()
	: running_(false), should_quit_(false), event_processed_(false)
{
	loop_ = uv_loop_new();
	wakuper_ = new uv_async_t;
	timer_ = new uv_timer_t;
	uv_async_init(loop_, wakuper_, (uv_async_cb)OnUVAsync);
	uv_timer_init(loop_, timer_);
}

LibuvMessagePump::~LibuvMessagePump()
{
	// TODO(rtwang):
	// Recycle running watcher's to avoid memory leak

	uv_timer_stop(timer_);
	delete timer_;
	delete wakuper_;
	uv_loop_delete(loop_);
	loop_ = nullptr;
	timer_ = nullptr;
	wakuper_ = nullptr;
}

bool LibuvMessagePump::WatchFileDescriptor(Watcher *watcher, Event mode)
{
	if (watcher == nullptr)
		return false;
	if (!watcher->StartPoll(this, mode)) {
		return false;
	}
	return true;
}

void LibuvMessagePump::AddObserver(IOObserver* obs)
{
	io_observers_.AddObserver(obs);
}

void LibuvMessagePump::RemoveObserver(IOObserver* obs)
{
	io_observers_.RemoveObserver(obs);
}

static void OnUVTimer(uv_timer_t* handle, int status)
{
	// Nothing to do
}

void LibuvMessagePump::Run(Delegate* delegate)
{
	running_ = true;

	for (;;) {
		bool did_work = delegate->DoWork();
		if (should_quit_ || loop_ == nullptr)
			break;
		// Poll for new events once but don't block if there are no pending
		// events
		uv_run(loop_, UV_RUN_NOWAIT);
		did_work |= event_processed_;
		event_processed_ = false;
		if (should_quit_)
			break;

		// DoDelayedWork expects a pointer, but we use reference in our version
		TimeTicks next_time;
		did_work |= delegate->DoDelayedWork(next_time);
		if (should_quit_)
			break;

		if (did_work)
			continue;

		did_work = delegate->DoIdleWork();
		if (should_quit_)
			break;

		if (did_work)
			continue;

		// UV_RUN_ONCE tells libuv to only block once,
		// but to service all pending events when it wakes up.
		// Simplified: always run without timer for now
		uv_run(loop_, UV_RUN_ONCE);
	}

	should_quit_ = false;
}

void LibuvMessagePump::Quit()
{
	if (running_) {
		should_quit_ = true;
		ScheduleWork();
	}
}

void LibuvMessagePump::ScheduleWork()
{
	uv_async_send(wakuper_);
}

void LibuvMessagePump::ScheduleDelayedWork(const TimeTicks& delayed_work_time)
{
	// We know that we can't be blocked on Wait right now since this method can
	// only be called on the same thread as Run, so we only need to update our
	// record of how long to sleep when we do sleep.
	delayed_work_time_ = delayed_work_time;
}

void LibuvMessagePump::WillProcessIOEvent()
{
	// Simplified observer notification
	// Original nbase::AutoLazyEraser not used
	// Access observers via the Notify method
	io_observers_.Notify([](IOObserver* obs) {
		if (obs != nullptr)
			obs->WillProcessIOEvent();
	});
}

void LibuvMessagePump::DidProcessIOEvent()
{
	// Simplified observer notification
	// Original nbase::AutoLazyEraser not used
	// Access observers via the Notify method
	io_observers_.Notify([](IOObserver* obs) {
		if (obs != nullptr)
			obs->DidProcessIOEvent();
	});
}

void LibuvMessagePump::OnLibuvNotification(uv_poll_t *req,
										   int status,
										   int events)
{
	Watcher *watcher = static_cast<Watcher *>(req->data);
	LibuvMessagePump *pump = watcher->pump();

	//	DCHECK(watcher);
	//	DCHECK(pump != nullptr);
	pump->WillProcessIOEvent();
	watcher->OnNotification(watcher->fd_, (Event)events, status == -1);
	pump->event_processed_ = true;
	pump->DidProcessIOEvent();
}

LibuvMessagePump::Watcher::Watcher(int fd, bool socket)
	: fd_(fd), closing_(false), is_socket_(socket), handle_(nullptr), pump_(nullptr)
{

}

LibuvMessagePump::Watcher::~Watcher()
{
	// We should not call the destructor directly
	//	DCHECK(closing_);
	// Free the uv handle
	delete handle_;
}

bool LibuvMessagePump::Watcher::StartPoll(LibuvMessagePump *pump, Event mode)
{
	//	DCHECK(!closing_);
	if (pump_ != nullptr) {
		//		DCHECK(pump_ == pump);
		if (pump_ != pump) {
			LOG_ERR("Already attached to another pump\n");
			return false;
		}
	}
	// Allocate a handle if we have not do so.
	if (handle_ == NULL) {
		handle_ = new uv_poll_t;
		int r = is_socket_ ?
			uv_poll_init_socket(pump->loop_, handle_, fd_) :
			uv_poll_init(pump->loop_, handle_, fd_);
		if (r) {
			LOG_ERR("Init socket failed\n");
			return false;
		}
		handle_->data = this;
	}
	// Change poll mode
	if (uv_poll_start(handle_, mode, LibuvMessagePump::OnLibuvNotification)) {
		LOG_ERR("Poll start failed\n");
		return false;
	}
	pump_ = pump;
	return true;
}

void LibuvMessagePump::Watcher::OnUVClose(uv_handle_t *handle)
{
	LibuvMessagePump::Watcher *self =
		reinterpret_cast<LibuvMessagePump::Watcher *>(handle->data);
	self->InternalRelease();
}

void LibuvMessagePump::Watcher::CloseAndAutoRelease()
{
	if (closing_)
		return;
	closing_ = true;
	if (pump_ == nullptr) {
		InternalRelease();
		return;
	}

	// The watcher is being referenced by libuv, so we should close it.
	if (!uv_is_closing((uv_handle_t *)handle_)) {
		uv_poll_stop(handle_);
		// Delayed close & delete
		uv_close((uv_handle_t *)handle_, OnUVClose);
	}
}

void LibuvMessagePump::Watcher::InternalRelease()
{
	OnBeingDestroyed();
	delete this;
}


UvMessageLoop::UvMessageLoop()
{
	// Simplified initialization - no message loop support yet
	// pump_ and type_ members not available in this implementation
}

void UvMessageLoop::AddToIncomingQueue(const PendingTask &task)
{
	// Message queue not fully implemented - task discarded
	// This method would normally add tasks to the queue thread-safely
}

void UvMessageLoop::AddIOObserver(IOObserver* observer)
{
	//	DCHECK(this == current());
	// Observer list not fully implemented
	// static_cast<LibuvMessagePump *>(pump())->AddObserver(observer);
}

void UvMessageLoop::RemoveIOObserver(IOObserver *observer)
{
	//	DCHECK(this == current());
	// Observer list not fully implemented
	// static_cast<LibuvMessagePump *>(pump())->RemoveObserver(observer);
}

bool UvMessageLoop::WatchFileDescriptor(Watcher *watcher, Event event)
{
	//	DCHECK(this == current());
	// File descriptor watching not fully implemented
	return false;
}


} // namespace net
