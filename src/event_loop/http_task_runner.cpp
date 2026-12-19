#include "http_task_runner.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <limits>
#include <utility>
#include <vector>

namespace net {

thread_local HttpTaskRunner* HttpTaskRunner::current_runner_ = nullptr;

HttpTaskRunner::HttpTaskRunner() = default;

HttpTaskRunner::~HttpTaskRunner() {
    StopAndJoin();
}

bool HttpTaskRunner::Start() {
    std::call_once(start_once_, [this]() {
        init_future_ = init_promise_.get_future().share();
        auto self = shared_from_this();
        worker_ = std::thread([self]() { self->ThreadMain(); });
    });
    return init_future_.get();
}

void HttpTaskRunner::ThreadMain() {
    RunLoop(&init_promise_);
}

void HttpTaskRunner::RunOnCurrentThread() {
    if (worker_.joinable() || running_on_current_thread_)
        return;
    running_on_current_thread_ = true;
    RunLoop(nullptr);
    running_on_current_thread_ = false;
}

bool HttpTaskRunner::InitializeLoop() {
    loop_ = new uv_loop_t();
    if (uv_loop_init(loop_) != 0) {
        // GCOVR_EXCL_START: requires uv_loop_init failure injection.
        delete loop_;
        loop_ = nullptr;
        return false;
        // GCOVR_EXCL_STOP
    }

    wakeup_ = new uv_async_t();
    wakeup_->data = this;
    if (uv_async_init(loop_, wakeup_, &HttpTaskRunner::OnAsync) != 0) {
        // GCOVR_EXCL_START: requires uv_async_init failure injection.
        delete wakeup_;
        wakeup_ = nullptr;
        uv_loop_close(loop_);
        delete loop_;
        loop_ = nullptr;
        return false;
        // GCOVR_EXCL_STOP
    }

    timer_ = new uv_timer_t();
    timer_->data = this;
    if (uv_timer_init(loop_, timer_) != 0) {
        // GCOVR_EXCL_START: requires uv_timer_init failure injection.
        uv_close(reinterpret_cast<uv_handle_t*>(wakeup_),
                 &HttpTaskRunner::OnAsyncClosed);
        wakeup_ = nullptr;
        delete timer_;
        timer_ = nullptr;
        uv_run(loop_, UV_RUN_DEFAULT);
        uv_loop_close(loop_);
        delete loop_;
        loop_ = nullptr;
        return false;
        // GCOVR_EXCL_STOP
    }

    return true;
}

void HttpTaskRunner::RunLoop(std::promise<bool>* init_promise) {
    const bool initialized = InitializeLoop();
    loop_thread_id_ = std::this_thread::get_id();
    current_runner_ = this;

    if (init_promise != nullptr)
        init_promise->set_value(initialized);

    if (!initialized) {
        current_runner_ = nullptr;
        loop_thread_id_ = {};
        return;
    }

    if (shutting_down_.load(std::memory_order_acquire)) {
        CloseRunnerHandles();
    } else {
        bool has_queued_tasks = false;
        {
            std::lock_guard<std::mutex> lock(task_mutex_);
            has_queued_tasks = !immediate_tasks_.empty();
        }
        if (has_queued_tasks)
            ScheduleWakeup();
    }

    uv_run(loop_, UV_RUN_DEFAULT);

    current_runner_ = nullptr;
    loop_thread_id_ = {};

    int result = uv_loop_close(loop_);
    if (result == UV_EBUSY) {
        // GCOVR_EXCL_START: requires a leaked external uv watcher.
        // Closing handles may still have pending close callbacks. Drain them
        // once more before giving up. A persistent EBUSY means a watcher was
        // leaked by its owner.
        uv_run(loop_, UV_RUN_DEFAULT);
        result = uv_loop_close(loop_);
        // GCOVR_EXCL_STOP
    }
    if (result == 0) {
        delete loop_;
    } else {
        // GCOVR_EXCL_START: persistent loop-close failure requires a leaked watcher.
        std::cerr << "ERROR: failed to close UV loop, result=" << result
                  << "; leaking loop memory to avoid use-after-free\n";
        // GCOVR_EXCL_STOP
    }
    loop_ = nullptr;
}

bool HttpTaskRunner::BelongsToCurrentThread() const {
    return loop_thread_id_ == std::this_thread::get_id();
}

HttpTaskRunner* HttpTaskRunner::Current() {
    return current_runner_;
}

bool HttpTaskRunner::PostTask(Task task) {
    if (!task || shutting_down_.load(std::memory_order_acquire))
        return false;

    {
        std::lock_guard<std::mutex> lock(task_mutex_);
        if (shutting_down_.load(std::memory_order_acquire))
            return false;
        immediate_tasks_.push_back(std::move(task));
    }
    ScheduleWakeup();
    return true;
}

void HttpTaskRunner::ScheduleWakeup() {
    std::lock_guard<std::mutex> lock(wakeup_mutex_);
    if (wakeup_ == nullptr || wakeup_closed_)
        return;
    uv_async_send(wakeup_);
}

void HttpTaskRunner::OnAsync(uv_async_t* handle) {
    auto* runner = static_cast<HttpTaskRunner*>(handle->data);
    if (runner == nullptr)
        return;
    if (runner->shutting_down_.load(std::memory_order_acquire)) {
        runner->CloseRunnerHandles();
        return;
    }
    runner->ProcessImmediateTasks();
}

void HttpTaskRunner::ProcessImmediateTasks() {
    for (;;) {
        std::deque<Task> tasks;
        {
            std::lock_guard<std::mutex> lock(task_mutex_);
            if (immediate_tasks_.empty())
                return;
            tasks.swap(immediate_tasks_);
        }

        for (Task& task : tasks) {
            if (shutting_down_.load(std::memory_order_acquire))
                return;
            try {
                task();
            } catch (...) {
                // Task exceptions must not escape through libuv's C stack.
            }
        }

        if (shutting_down_.load(std::memory_order_acquire))
            return;
    }
}

void HttpTaskRunner::BeginShutdown() {
    bool expected = false;
    if (!shutting_down_.compare_exchange_strong(expected, true,
                                                std::memory_order_acq_rel)) {
        return;
    }

    if (BelongsToCurrentThread()) {
        CloseRunnerHandles();
        return;
    }

    {
        std::lock_guard<std::mutex> lock(task_mutex_);
        immediate_tasks_.push_back([this]() { CloseRunnerHandles(); });
    }
    ScheduleWakeup();
}

void HttpTaskRunner::CloseRunnerHandles() {
    timers_.clear();
    {
        std::lock_guard<std::mutex> lock(cancelled_mutex_);
        cancelled_timers_.clear();
    }

    if (timer_ != nullptr) {
        uv_timer_stop(timer_);
        uv_close(reinterpret_cast<uv_handle_t*>(timer_),
                 &HttpTaskRunner::OnTimerClosed);
        timer_ = nullptr;
    }

    std::lock_guard<std::mutex> lock(wakeup_mutex_);
    if (wakeup_ != nullptr) {
        wakeup_closed_ = true;
        uv_close(reinterpret_cast<uv_handle_t*>(wakeup_),
                 &HttpTaskRunner::OnAsyncClosed);
        wakeup_ = nullptr;
    }
}

void HttpTaskRunner::OnAsyncClosed(uv_handle_t* handle) {
    delete reinterpret_cast<uv_async_t*>(handle);
}

void HttpTaskRunner::OnTimerClosed(uv_handle_t* handle) {
    delete reinterpret_cast<uv_timer_t*>(handle);
}

void HttpTaskRunner::StopAndJoin() {
    if (worker_.joinable() &&
        worker_.get_id() == std::this_thread::get_id()) {
        // Destroying the runner on its own worker thread is deferred by the
        // shared self-reference held by ThreadMain().
        BeginShutdown();
        worker_.detach();
        return;
    }

    BeginShutdown();
    if (worker_.joinable())
        worker_.join();
}

HttpTaskRunner::TimerId HttpTaskRunner::PostDelayedTask(
    std::chrono::milliseconds delay, Task task) {
    if (!task || shutting_down_.load(std::memory_order_acquire))
        return 0;

    const TimerId id = next_timer_id_.fetch_add(1, std::memory_order_relaxed);
    if (id == 0) {
        // GCOVR_EXCL_START: requires 2^64 timer IDs and counter wrap.
        return 0;
        // GCOVR_EXCL_STOP
    }

    if (delay.count() < 0)
        delay = std::chrono::milliseconds(0);
    const Clock::time_point due = Clock::now() + delay;

    if (BelongsToCurrentThread()) {
        AddTimerOnLoop(id, due, std::move(task));
    } else {
        const bool posted = PostTask(
            [this, id, due, task = std::move(task)]() mutable {
                AddTimerOnLoop(id, due, std::move(task));
            });
        if (!posted)
            return 0;
    }
    return id;
}

void HttpTaskRunner::CancelTimer(TimerId timer_id) {
    if (timer_id == 0)
        return;

    {
        std::lock_guard<std::mutex> lock(cancelled_mutex_);
        cancelled_timers_.insert(timer_id);
    }

    if (BelongsToCurrentThread()) {
        CancelTimerOnLoop(timer_id);
    } else {
        PostTask([this, timer_id]() { CancelTimerOnLoop(timer_id); });
    }
}

void HttpTaskRunner::AddTimerOnLoop(TimerId id, Clock::time_point due,
                                    Task task) {
    if (shutting_down_.load(std::memory_order_acquire))
        return;

    {
        std::lock_guard<std::mutex> lock(cancelled_mutex_);
        if (cancelled_timers_.erase(id) > 0)
            return;
    }

    timers_.emplace(id, TimerEntry{due, std::move(task)});
    ArmTimerOnLoop();
}

void HttpTaskRunner::CancelTimerOnLoop(TimerId id) {
    timers_.erase(id);
    {
        std::lock_guard<std::mutex> lock(cancelled_mutex_);
        cancelled_timers_.erase(id);
    }
    ArmTimerOnLoop();
}

void HttpTaskRunner::ArmTimerOnLoop() {
    if (timer_ == nullptr || shutting_down_.load(std::memory_order_acquire))
        return;

    if (timers_.empty()) {
        uv_timer_stop(timer_);
        return;
    }

    auto earliest = timers_.begin();
    for (auto it = timers_.begin(); it != timers_.end(); ++it) {
        if (it->second.due < earliest->second.due)
            earliest = it;
    }

    const auto now = Clock::now();
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
        earliest->second.due - now);
    uint64_t timeout_ms = 0;
    if (remaining.count() > 0) {
        if (static_cast<uintmax_t>(remaining.count()) >
            std::numeric_limits<uint64_t>::max()) {
            // GCOVR_EXCL_START: steady-clock durations cannot exceed this in practice.
            timeout_ms = std::numeric_limits<uint64_t>::max();
            // GCOVR_EXCL_STOP
        } else {
            timeout_ms = static_cast<uint64_t>(remaining.count());
        }
    }
    uv_timer_start(timer_, &HttpTaskRunner::OnTimer, timeout_ms, 0);
}

void HttpTaskRunner::OnTimer(uv_timer_t* handle) {
    auto* runner = static_cast<HttpTaskRunner*>(handle->data);
    if (runner != nullptr)
        runner->ProcessDueTimersOnLoop();
}

void HttpTaskRunner::ProcessDueTimersOnLoop() {
    const auto now = Clock::now();
    std::vector<TimerId> due_ids;
    for (const auto& entry : timers_) {
        if (entry.second.due <= now)
            due_ids.push_back(entry.first);
    }

    std::vector<Task> runnable;
    {
        std::lock_guard<std::mutex> lock(cancelled_mutex_);
        for (TimerId id : due_ids) {
            auto it = timers_.find(id);
            if (it == timers_.end())
                continue;
            if (cancelled_timers_.erase(id) > 0) {
                timers_.erase(it);
                continue;
            }
            runnable.push_back(std::move(it->second.task));
            timers_.erase(it);
        }
    }

    ArmTimerOnLoop();

    for (Task& task : runnable) {
        if (shutting_down_.load(std::memory_order_acquire))
            break;
        try {
            task();
        } catch (...) {
            // Ignore task exceptions to keep the loop alive.
        }
    }
}

} // namespace net
