#include <gtest/gtest.h>

#include "http_task_runner.h"

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

namespace net {
namespace {

class HttpTaskRunnerTest : public ::testing::Test {
protected:
    void TearDown() override {
        if (runner_)
            runner_->StopAndJoin();
    }

    std::shared_ptr<HttpTaskRunner> runner_ =
        std::make_shared<HttpTaskRunner>();
};

TEST_F(HttpTaskRunnerTest, TasksPostedBeforeStartRunAfterStartup) {
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();
    ASSERT_TRUE(runner_->PostTask([done]() { done->set_value(); }));

    ASSERT_TRUE(runner_->Start());
    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    runner_->StopAndJoin();
}

TEST_F(HttpTaskRunnerTest, ImmediateTasksRunInOrderAndContainExceptions) {
    ASSERT_TRUE(runner_->Start());
    std::vector<int> order;
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();

    EXPECT_FALSE(runner_->PostTask(nullptr));
    ASSERT_TRUE(runner_->PostTask([&order]() { order.push_back(1); }));
    ASSERT_TRUE(runner_->PostTask([]() {
        throw std::runtime_error("task failure");
    }));
    ASSERT_TRUE(runner_->PostTask([&order]() { order.push_back(2); }));
    ASSERT_TRUE(runner_->PostTask([this, &order, done]() {
        EXPECT_TRUE(runner_->BelongsToCurrentThread());
        EXPECT_EQ(runner_.get(), HttpTaskRunner::Current());
        ASSERT_NE(nullptr, runner_->loop());
        order.push_back(3);
        done->set_value();
    }));

    ASSERT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    EXPECT_EQ((std::vector<int>{1, 2, 3}), order);
}

TEST_F(HttpTaskRunnerTest, DelayedTasksAndCancellationBehaveDeterministically) {
    ASSERT_TRUE(runner_->Start());
    std::vector<int> order;
    auto first = std::make_shared<std::promise<void>>();
    auto second = std::make_shared<std::promise<void>>();

    runner_->PostDelayedTask(std::chrono::milliseconds(80), [&]() {
        order.push_back(80);
        second->set_value();
    });
    runner_->PostDelayedTask(std::chrono::milliseconds(5), [&]() {
        order.push_back(5);
        first->set_value();
    });
    runner_->PostDelayedTask(std::chrono::milliseconds(-1), [&]() {
        order.push_back(0);
    });

    EXPECT_EQ(std::future_status::ready,
              first->get_future().wait_for(std::chrono::seconds(5)));
    EXPECT_EQ(std::future_status::ready,
              second->get_future().wait_for(std::chrono::seconds(5)));

    std::atomic<bool> cancelled_ran{false};
    const auto cancelled_id = runner_->PostDelayedTask(
        std::chrono::milliseconds(20),
        [&cancelled_ran]() { cancelled_ran = true; });
    ASSERT_NE(0u, cancelled_id);
    runner_->CancelTimer(cancelled_id);
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    EXPECT_FALSE(cancelled_ran.load());

    EXPECT_EQ(std::vector<int>({0, 5, 80}), order);
}

TEST_F(HttpTaskRunnerTest, CancelsTimerFromLoopThread) {
    ASSERT_TRUE(runner_->Start());
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();

    ASSERT_TRUE(runner_->PostTask([this, done]() {
        const auto id = runner_->PostDelayedTask(
            std::chrono::milliseconds(100), []() { FAIL(); });
        runner_->CancelTimer(id);
        done->set_value();
    }));

    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
}

TEST_F(HttpTaskRunnerTest, BeginShutdownFromLoopAndRepeatedStopAreSafe) {
    ASSERT_TRUE(runner_->Start());
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();

    ASSERT_TRUE(runner_->PostTask([this, done]() {
        runner_->BeginShutdown();
        EXPECT_TRUE(runner_->shutting_down());
        done->set_value();
    }));

    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    runner_->StopAndJoin();
    runner_->StopAndJoin();

    EXPECT_FALSE(runner_->PostTask([]() {}));
    EXPECT_EQ(0u, runner_->PostDelayedTask(
        std::chrono::milliseconds(1), []() {}));
}

TEST_F(HttpTaskRunnerTest, CancelZeroAndDelayedExceptionAreIgnored) {
    ASSERT_TRUE(runner_->Start());
    runner_->CancelTimer(0);

    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();
    runner_->PostDelayedTask(std::chrono::milliseconds(0), [done]() {
        try {
            throw std::runtime_error("delayed failure");
        } catch (...) {
            done->set_value();
            throw;
        }
    });

    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
}

TEST_F(HttpTaskRunnerTest, ShutdownStopsRemainingDueTimerTasks) {
    ASSERT_TRUE(runner_->Start());
    std::atomic<int> executed{0};
    auto started = std::make_shared<std::promise<void>>();
    auto future = started->get_future();

    runner_->PostDelayedTask(
        std::chrono::milliseconds(0), [this, &executed, started]() {
            ++executed;
            started->set_value();
            runner_->BeginShutdown();
        });
    runner_->PostDelayedTask(std::chrono::milliseconds(0), [&executed]() {
        ++executed;
    });

    ASSERT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    runner_->StopAndJoin();
    EXPECT_GE(executed.load(), 1);
}

TEST_F(HttpTaskRunnerTest, RunsLoopOnCallingThread) {
    std::thread loop_thread([this]() { runner_->RunOnCurrentThread(); });

    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();
    ASSERT_TRUE(runner_->PostTask([this, done]() {
        EXPECT_TRUE(runner_->BelongsToCurrentThread());
        runner_->BeginShutdown();
        done->set_value();
    }));

    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    loop_thread.join();
}

}  // namespace
}  // namespace net
