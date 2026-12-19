// Copyright (c) 2014, NetEase Inc. All rights reserved.
//
// wrt(guangguang)
// 2014/1/24
//
// IO message pump with libuv

#ifndef NET_CURL_LIBUV_MESSAGE_LOOP_H_
#define NET_CURL_LIBUV_MESSAGE_LOOP_H_

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <vector>

struct uv_poll_s;
struct uv_handle_s;
struct uv_loop_s;
struct uv_async_s;
struct uv_timer_s;
typedef struct uv_poll_s uv_poll_t;
typedef struct uv_loop_s uv_loop_t;
typedef struct uv_handle_s uv_handle_t;
typedef struct uv_async_s uv_async_t;
typedef struct uv_timer_s uv_timer_t;

namespace net
{

class HttpTaskRunner;

using TimeTicks = std::chrono::steady_clock::time_point;
using PendingTask = std::function<void()>;

// Simple observer list template to replace nbase::ObserverList.
template<typename T>
class ObserverList {
public:
    void AddObserver(T* obs) {
        observers_.push_back(obs);
    }
    void RemoveObserver(T* obs) {
        auto it = std::find(observers_.begin(), observers_.end(), obs);
        if (it != observers_.end())
            observers_.erase(it);
    }
    template<typename Func>
    void Notify(Func f) {
        // Copy so an observer removing itself cannot invalidate iteration.
        const auto observers = observers_;
        for (auto obs : observers) {
            if (obs != nullptr)
                f(obs);
        }
    }
private:
    std::vector<T*> observers_;
};

class MessagePump {
public:
    virtual ~MessagePump() = default;
    class Delegate {
    public:
        virtual ~Delegate() = default;
        virtual bool DoWork() = 0;
        virtual bool DoDelayedWork(TimeTicks& next_delay) = 0;
        virtual bool DoIdleWork() = 0;
    };
    virtual void Run(Delegate* delegate) = 0;
    virtual void Quit() = 0;
    virtual void ScheduleWork() = 0;
    virtual void ScheduleDelayedWork(const TimeTicks& delayed_work_time) = 0;
};

class LibuvMessagePump : public MessagePump
{
public:
    enum Event
    {
        NONE = 0,
        READ = 1 << 0,
        WRITE = 1 << 1,
        READ_WRITE = READ | WRITE
    };

    class IOObserver
    {
    public:
        IOObserver() = default;
        virtual void WillProcessIOEvent() = 0;
        virtual void DidProcessIOEvent() = 0;
    protected:
        virtual ~IOObserver() = default;
    };

    class Watcher
    {
    public:
        Watcher(int fd, bool socket = true);

        // Must be called when the watcher is no longer needed. The watcher is
        // deleted from its libuv close callback.
        void CloseAndAutoRelease();

        virtual void OnNotification(int fd, Event mode, bool error) = 0;
        virtual void OnBeingDestroyed() {}

    protected:
        virtual ~Watcher();

    private:
        friend class LibuvMessagePump;

        static void OnUVClose(uv_handle_t *handle);
        LibuvMessagePump* pump() const { return pump_; }
        bool StartPoll(LibuvMessagePump *pump, Event event);
        void InternalRelease();

        int fd_;
        bool closing_;
        bool is_socket_;
        uv_poll_t *handle_;
        LibuvMessagePump *pump_;
    };

    LibuvMessagePump();
    explicit LibuvMessagePump(std::shared_ptr<HttpTaskRunner> runner);
    ~LibuvMessagePump() override;

    bool WatchFileDescriptor(Watcher *watcher, Event mode);

    void AddObserver(IOObserver* obs);
    void RemoveObserver(IOObserver* obs);

    void Run(Delegate* delegate) override;
    void Quit() override;
    void ScheduleWork() override;
    void ScheduleDelayedWork(const TimeTicks& delayed_work_time) override;

    uv_loop_t* loop() const;
    std::shared_ptr<HttpTaskRunner> runner() const { return runner_; }

private:
    void WillProcessIOEvent();
    void DidProcessIOEvent();
    static void OnLibuvNotification(uv_poll_t *req, int status, int events);

    std::shared_ptr<HttpTaskRunner> runner_;
    bool owns_runner_;
    TimeTicks delayed_work_time_;
    ObserverList<IOObserver> io_observers_;
};

class CustomMessageLoop {
public:
    virtual ~CustomMessageLoop() = default;
    virtual void AddToIncomingQueue(const PendingTask& task) = 0;
};

class UvMessageLoop : public CustomMessageLoop
{
public:
    typedef LibuvMessagePump::Event Event;
    typedef LibuvMessagePump::Watcher Watcher;
    typedef LibuvMessagePump::IOObserver IOObserver;

    UvMessageLoop();
    explicit UvMessageLoop(std::shared_ptr<HttpTaskRunner> runner);
    ~UvMessageLoop() override;

    static UvMessageLoop* current();

    void AddToIncomingQueue(const PendingTask &task) override;

    void AddIOObserver(IOObserver *observer);
    void RemoveIOObserver(IOObserver *observer);
    bool WatchFileDescriptor(Watcher *watcher, Event mode);

    std::shared_ptr<HttpTaskRunner> runner() const { return runner_; }

private:
    std::shared_ptr<HttpTaskRunner> runner_;
    std::unique_ptr<LibuvMessagePump> pump_;
    static thread_local UvMessageLoop* current_loop_;
};

class UvMessageLoopFactiry {
public:
    UvMessageLoop* CreateMessageLoop() { return new UvMessageLoop(); }
};

} // namespace net

#endif // NET_CURL_LIBUV_MESSAGE_LOOP_H_
