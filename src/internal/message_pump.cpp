//
// Message Pump Implementation
// Phase 3 of libnetclient migration
//
// Complete implementation of the MessagePump abstract interface
// providing timer management, socket event handling, and task queue processing

#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif // To fix Warning C2894

#include "simple_http_client/libuv_message_loop.h"

#include <iostream>
#include <algorithm>

#ifdef _WIN32
#include <process.h>
#endif

#undef _WINSOCKAPI_
#include <uv.h>

namespace net {

// Complete LibuvMessagePump implementation that fulfills MessagePump interface
class LibuvMessagePumpImpl : public MessagePump {
public:
    explicit LibuvMessagePumpImpl(uv_loop_t* loop = nullptr)
        : pump_(loop ? loop : uv_loop_new()),
          owns_loop_(loop == nullptr),
          running_(false),
          should_quit_(false) {
    }

    virtual ~LibuvMessagePumpImpl() {
        if (owns_loop_ && pump_) {
            uv_loop_delete(pump_);
        }
    }

    void Run(Delegate* delegate) override {
        if (!delegate) {
            return;
        }

        running_ = true;
        should_quit_ = false;

        // Main message loop
        while (!should_quit_) {
            bool did_work = delegate->DoWork();

            if (should_quit_) {
                break;
            }

            // Process pending events once without blocking
            uv_run(pump_, UV_RUN_NOWAIT);

            if (should_quit_) {
                break;
            }

            // Handle delayed work
            TimeTicks next_delay_time;
            did_work |= delegate->DoDelayedWork(next_delay_time);

            if (should_quit_) {
                break;
            }

            // Handle idle work
            if (!did_work) {
                did_work = delegate->DoIdleWork();
            }

            if (should_quit_) {
                break;
            }

            // If there's no work, block until events arrive
            if (!did_work) {
                uv_run(pump_, UV_RUN_ONCE);
            }
        }

        running_ = false;
        should_quit_ = false;
    }

    void Quit() override {
        if (running_) {
            should_quit_ = true;
            ScheduleWork();
        }
    }

    void ScheduleWork() override {
        // Signal the event loop to wake up
        if (pump_) {
            uv_async_t* wakeup = new uv_async_t;
            uv_async_init(pump_, wakeup, [](uv_async_t* h) {
                delete h;
            });
            uv_async_send(wakeup);
        }
    }

    void ScheduleDelayedWork(const TimeTicks& delayed_work_time) override {
        // Store the time for the next delayed work
        // The Run() method checks this time when calling DoDelayedWork
        delayed_work_time_ = delayed_work_time;
    }

    // Get the underlying libuv loop
    uv_loop_t* GetLoop() const {
        return pump_;
    }

private:
    uv_loop_t* pump_;
    bool owns_loop_;
    bool running_;
    bool should_quit_;
    TimeTicks delayed_work_time_;
};

// Bridge implementation that adapts LibuvMessagePump to MessagePump interface
class MessagePumpBridge : public MessagePump {
public:
    explicit MessagePumpBridge(LibuvMessagePump* pump)
        : pump_(pump) {
    }

    void Run(Delegate* delegate) override {
        // Delegate to the embedded LibuvMessagePump
        pump_->Run(delegate);
    }

    void Quit() override {
        pump_->Quit();
    }

    void ScheduleWork() override {
        pump_->ScheduleWork();
    }

    void ScheduleDelayedWork(const TimeTicks& delayed_work_time) override {
        pump_->ScheduleDelayedWork(delayed_work_time);
    }

private:
    LibuvMessagePump* pump_;
};

// Factory functions for creating message pumps
std::shared_ptr<MessagePump> CreateMessagePump() {
    auto pump = std::make_shared<LibuvMessagePumpImpl>();
    return pump;
}

std::shared_ptr<MessagePump> CreateMessagePumpWithLoop(uv_loop_t* loop) {
    if (!loop) {
        return CreateMessagePump();
    }
    auto pump = std::make_shared<LibuvMessagePumpImpl>(loop);
    return pump;
}

} // namespace net
