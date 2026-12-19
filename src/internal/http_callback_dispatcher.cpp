#include "http_callback_dispatcher.h"

#include <utility>

namespace net {

HttpCallbackDispatcher::HttpCallbackDispatcher()
    : thread_([this]() { Run(); }) {
}

HttpCallbackDispatcher::~HttpCallbackDispatcher() {
    Stop();
}

void HttpCallbackDispatcher::Post(std::function<void()> callback) {
    if (!callback)
        return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_)
            return;
        callbacks_.push_back(std::move(callback));
    }
    cv_.notify_one();
}

void HttpCallbackDispatcher::Stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    cv_.notify_all();

    // A callback must not join its own dispatcher thread. If this happens,
    // mark shutdown and let a later Stop/destructor perform the join.
    if (thread_.joinable() &&
        thread_.get_id() != std::this_thread::get_id()) {
        thread_.join();
    }
}

void HttpCallbackDispatcher::Run() {
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;) {
        cv_.wait(lock, [this]() {
            return stopping_ || !callbacks_.empty();
        });

        if (callbacks_.empty()) {
            if (stopping_)
                return;
            continue;
        }

        auto callback = std::move(callbacks_.front());
        callbacks_.pop_front();
        lock.unlock();
        try {
            callback();
        } catch (...) {
            // User callbacks must not terminate the dispatcher thread.
        }
        lock.lock();
    }
}

} // namespace net
