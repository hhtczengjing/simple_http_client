#ifndef SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_TASK_RUNNER_H_
#define SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_TASK_RUNNER_H_

#include <uv.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace net {

// A small thread-safe task runner owned by one libuv loop thread.
//
// Immediate tasks are awakened through uv_async_t. Delayed tasks share one
// uv_timer_t and are identified by a monotonic TimerId; cancellation is a
// generation check, so a stale queued task can never invoke a new timer.
class HttpTaskRunner : public std::enable_shared_from_this<HttpTaskRunner> {
public:
    using Task = std::function<void()>;
    using TimerId = uint64_t;
    using Clock = std::chrono::steady_clock;

    HttpTaskRunner();
    ~HttpTaskRunner();

    HttpTaskRunner(const HttpTaskRunner&) = delete;
    HttpTaskRunner& operator=(const HttpTaskRunner&) = delete;

    // Starts the worker thread and waits until the loop is initialized.
    bool Start();

    // Runs the loop on the calling thread. Mainly useful for a caller that
    // already owns its thread. Start() and RunOnCurrentThread() are mutually
    // exclusive for a given runner.
    void RunOnCurrentThread();

    // External-thread shutdown. Must not be called from the loop thread;
    // use BeginShutdown() there instead.
    void StopAndJoin();

    // Thread-safe. Once called, new immediate/delayed work is rejected and the
    // loop begins closing its own async/timer handles.
    void BeginShutdown();

    bool PostTask(Task task);
    TimerId PostDelayedTask(std::chrono::milliseconds delay, Task task);
    void CancelTimer(TimerId timer_id);

    bool BelongsToCurrentThread() const;
    static HttpTaskRunner* Current();

    // Only safe to call on the loop thread while it is running.
    uv_loop_t* loop() const { return loop_; }

    bool shutting_down() const {
        return shutting_down_.load(std::memory_order_acquire);
    }

private:
    struct TimerEntry {
        Clock::time_point due;
        Task task;
    };

    void ThreadMain();
    void RunLoop(std::promise<bool>* init_promise);
    bool InitializeLoop();
    void CloseRunnerHandles();
    void ProcessImmediateTasks();
    void ScheduleWakeup();

    void AddTimerOnLoop(TimerId id, Clock::time_point due, Task task);
    void CancelTimerOnLoop(TimerId id);
    void ArmTimerOnLoop();
    void ProcessDueTimersOnLoop();

    static void OnAsync(uv_async_t* handle);
    static void OnTimer(uv_timer_t* handle);
    static void OnAsyncClosed(uv_handle_t* handle);
    static void OnTimerClosed(uv_handle_t* handle);

    uv_loop_t* loop_ = nullptr;
    uv_async_t* wakeup_ = nullptr;
    uv_timer_t* timer_ = nullptr;

    std::thread worker_;
    std::thread::id loop_thread_id_;
    std::shared_future<bool> init_future_;
    std::promise<bool> init_promise_;
    std::once_flag start_once_;
    bool running_on_current_thread_ = false;

    std::atomic<bool> shutting_down_{false};
    std::atomic<TimerId> next_timer_id_{1};

    std::mutex task_mutex_;
    std::deque<Task> immediate_tasks_;

    std::mutex wakeup_mutex_;
    bool wakeup_closed_ = false;

    // The following maps are loop-thread only, except cancelled_timers_,
    // which may be updated by CancelTimer() from any thread.
    std::unordered_map<TimerId, TimerEntry> timers_;
    std::mutex cancelled_mutex_;
    std::unordered_set<TimerId> cancelled_timers_;

    static thread_local HttpTaskRunner* current_runner_;
};

} // namespace net

#endif // SIMPLE_HTTP_CLIENT_INTERNAL_HTTP_TASK_RUNNER_H_
