// Copyright (c) 2014, NetEase Inc. All rights reserved.
//
// wrt(guangguang)
// 2014/1/24
//
// IO message pump with libuv

#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif

#include "simple_http_client/libuv_message_loop.h"
#include "http_task_runner.h"

#include <iostream>

#ifdef _WIN32
#include <process.h>
#endif

#undef _WINSOCKAPI_
#include <uv.h>

namespace net
{

thread_local UvMessageLoop* UvMessageLoop::current_loop_ = nullptr;

LibuvMessagePump::LibuvMessagePump()
    : LibuvMessagePump(std::make_shared<HttpTaskRunner>())
{
    owns_runner_ = true;
}

LibuvMessagePump::LibuvMessagePump(
    std::shared_ptr<HttpTaskRunner> runner)
    : runner_(std::move(runner)), owns_runner_(false)
{
    if (!runner_) {
        runner_ = std::make_shared<HttpTaskRunner>();
        owns_runner_ = true;
    }
}

LibuvMessagePump::~LibuvMessagePump()
{
    if (owns_runner_ && runner_)
        runner_->StopAndJoin();
}

uv_loop_t* LibuvMessagePump::loop() const
{
    return runner_ ? runner_->loop() : nullptr;
}

bool LibuvMessagePump::WatchFileDescriptor(Watcher *watcher, Event mode)
{
    if (watcher == nullptr)
        return false;
    return watcher->StartPoll(this, mode);
}

void LibuvMessagePump::AddObserver(IOObserver* obs)
{
    io_observers_.AddObserver(obs);
}

void LibuvMessagePump::RemoveObserver(IOObserver* obs)
{
    io_observers_.RemoveObserver(obs);
}

void LibuvMessagePump::Run(Delegate* delegate)
{
    (void)delegate;
    if (runner_)
        runner_->RunOnCurrentThread();
}

void LibuvMessagePump::Quit()
{
    if (runner_)
        runner_->BeginShutdown();
}

void LibuvMessagePump::ScheduleWork()
{
    if (runner_)
        runner_->PostTask([]() {});
}

void LibuvMessagePump::ScheduleDelayedWork(
    const TimeTicks& delayed_work_time)
{
    delayed_work_time_ = delayed_work_time;
}

void LibuvMessagePump::WillProcessIOEvent()
{
    io_observers_.Notify([](IOObserver* obs) {
        obs->WillProcessIOEvent();
    });
}

void LibuvMessagePump::DidProcessIOEvent()
{
    io_observers_.Notify([](IOObserver* obs) {
        obs->DidProcessIOEvent();
    });
}

void LibuvMessagePump::OnLibuvNotification(uv_poll_t *req,
                                           int status,
                                           int events)
{
    auto* watcher = static_cast<Watcher *>(req->data);
    if (watcher == nullptr)
        return;
    LibuvMessagePump* pump = watcher->pump();
    if (pump == nullptr)
        return;

    pump->WillProcessIOEvent();
    watcher->OnNotification(watcher->fd_, (Event)events, status == -1);
    pump->DidProcessIOEvent();
}

LibuvMessagePump::Watcher::Watcher(int fd, bool socket)
    : fd_(fd), closing_(false), is_socket_(socket),
      handle_(nullptr), pump_(nullptr)
{
}

LibuvMessagePump::Watcher::~Watcher()
{
    delete handle_;
    handle_ = nullptr;
}

bool LibuvMessagePump::Watcher::StartPoll(LibuvMessagePump *pump, Event mode)
{
    if (pump == nullptr || pump->loop() == nullptr)
        return false;
    if (pump_ != nullptr && pump_ != pump)
        return false;

    if (handle_ == nullptr) {
        handle_ = new uv_poll_t;
        uv_loop_t* loop = pump->loop();
        const int result = is_socket_
            ? uv_poll_init_socket(loop, handle_, fd_)
            : uv_poll_init(loop, handle_, fd_);
        if (result != 0) {
            delete handle_;
            handle_ = nullptr;
            return false;
        }
        handle_->data = this;
        pump_ = pump;
    }

    if (uv_poll_start(handle_, mode,
                      &LibuvMessagePump::OnLibuvNotification) != 0) {
        // Keep pump_ set so CloseAndAutoRelease() can close the initialized
        // handle even when starting polling failed.
        return false;
    }

    pump_ = pump;
    return true;
}

void LibuvMessagePump::Watcher::OnUVClose(uv_handle_t *handle)
{
    auto* self = reinterpret_cast<LibuvMessagePump::Watcher *>(handle->data);
    if (self != nullptr)
        self->InternalRelease();
}

void LibuvMessagePump::Watcher::CloseAndAutoRelease()
{
    if (closing_)
        return;
    closing_ = true;

    if (pump_ == nullptr || handle_ == nullptr) {
        InternalRelease();
        return;
    }

    if (!uv_is_closing(reinterpret_cast<uv_handle_t *>(handle_))) {
        uv_poll_stop(handle_);
        uv_close(reinterpret_cast<uv_handle_t *>(handle_), &OnUVClose);
    } else {
        // libuv is already closing the handle; its close callback will release.
    }
}

void LibuvMessagePump::Watcher::InternalRelease()
{
    OnBeingDestroyed();
    delete this;
}

UvMessageLoop::UvMessageLoop()
    : UvMessageLoop(std::make_shared<HttpTaskRunner>())
{
}

UvMessageLoop::UvMessageLoop(std::shared_ptr<HttpTaskRunner> runner)
    : runner_(std::move(runner)),
      pump_(std::unique_ptr<LibuvMessagePump>(new LibuvMessagePump(runner_)))
{
    if (runner_ && runner_->BelongsToCurrentThread())
        current_loop_ = this;
}

UvMessageLoop::~UvMessageLoop()
{
    if (current_loop_ == this)
        current_loop_ = nullptr;
    if (runner_ && runner_->BelongsToCurrentThread())
        runner_->BeginShutdown();
}

UvMessageLoop* UvMessageLoop::current()
{
    return current_loop_;
}

void UvMessageLoop::AddToIncomingQueue(const PendingTask &task)
{
    if (runner_)
        runner_->PostTask(task);
}

void UvMessageLoop::AddIOObserver(IOObserver* observer)
{
    if (pump_)
        pump_->AddObserver(observer);
}

void UvMessageLoop::RemoveIOObserver(IOObserver *observer)
{
    if (pump_)
        pump_->RemoveObserver(observer);
}

bool UvMessageLoop::WatchFileDescriptor(Watcher *watcher, Event event)
{
    return pump_ && pump_->WatchFileDescriptor(watcher, event);
}

} // namespace net
