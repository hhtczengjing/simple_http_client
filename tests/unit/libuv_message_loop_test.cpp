#include <gtest/gtest.h>

#include "http_task_runner.h"
#include <simple_http_client/libuv_message_loop.h>

#include <chrono>
#include <future>
#include <memory>
#include <thread>

#ifndef _WIN32
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace net {
namespace {

class FakeObserver : public LibuvMessagePump::IOObserver {
public:
    void WillProcessIOEvent() override { ++will_count; }
    void DidProcessIOEvent() override { ++did_count; }

    int will_count = 0;
    int did_count = 0;
};

class TestWatcher : public LibuvMessagePump::Watcher {
public:
    TestWatcher(int fd, bool socket) : Watcher(fd, socket) {}

    void OnNotification(int, LibuvMessagePump::Event, bool) override {
        try {
            notified.set_value();
        } catch (...) {
        }
    }

    void OnBeingDestroyed() override {
        try {
            destroyed.set_value();
        } catch (...) {
        }
    }

    std::promise<void> notified;
    std::promise<void> destroyed;
};

TEST(LibuvMessageLoopTest, ObserverListAddsRemovesAndNotifies) {
    ObserverList<FakeObserver> observers;
    FakeObserver first;
    FakeObserver second;

    observers.AddObserver(&first);
    observers.AddObserver(&second);
    observers.AddObserver(nullptr);

    int notifications = 0;
    observers.Notify([&notifications](FakeObserver* observer) {
        ++notifications;
        observer->WillProcessIOEvent();
    });
    EXPECT_EQ(2, notifications);
    EXPECT_EQ(1, first.will_count);
    EXPECT_EQ(1, second.will_count);

    observers.RemoveObserver(&first);
    observers.RemoveObserver(&first);
    observers.Notify([](FakeObserver* observer) {
        observer->DidProcessIOEvent();
    });
    EXPECT_EQ(0, first.did_count);
    EXPECT_EQ(1, second.did_count);
}

TEST(LibuvMessageLoopTest, ObserverRemovalDuringNotificationIsSafe) {
    ObserverList<FakeObserver> observers;
    FakeObserver first;
    FakeObserver second;
    observers.AddObserver(&first);
    observers.AddObserver(&second);

    observers.Notify([&](FakeObserver* observer) {
        if (observer == &first)
            observers.RemoveObserver(&first);
    });

    observers.Notify([](FakeObserver* observer) {
        observer->WillProcessIOEvent();
    });
    EXPECT_EQ(0, first.will_count);
    EXPECT_EQ(1, second.will_count);
}

TEST(LibuvMessageLoopTest, PumpHandlesNullWatcherAndPreStartConfiguration) {
    LibuvMessagePump pump;
    EXPECT_EQ(nullptr, pump.loop());
    EXPECT_FALSE(pump.WatchFileDescriptor(nullptr, LibuvMessagePump::READ));

    pump.ScheduleWork();
    pump.ScheduleDelayedWork(TimeTicks{});
    pump.AddObserver(nullptr);
    pump.RemoveObserver(nullptr);
    pump.Quit();
}

TEST(LibuvMessageLoopTest, WatcherWithoutPumpReleasesItself) {
    auto watcher = std::make_unique<TestWatcher>(-1, false);
    auto future = watcher->destroyed.get_future();
    watcher.release()->CloseAndAutoRelease();
    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
}

TEST(LibuvMessageLoopTest, NullRunnerIsReplacedByOwnedRunner) {
    LibuvMessagePump pump(nullptr);
    EXPECT_NE(nullptr, pump.runner());
}

TEST(LibuvMessageLoopTest, PumpDelegatesToRunningRunner) {
    auto runner = std::make_shared<HttpTaskRunner>();
    ASSERT_TRUE(runner->Start());

    {
        LibuvMessagePump pump(runner);
        EXPECT_EQ(runner, pump.runner());
        EXPECT_NE(nullptr, pump.loop());
        EXPECT_FALSE(pump.WatchFileDescriptor(nullptr, LibuvMessagePump::NONE));

        FakeObserver observer;
        pump.AddObserver(&observer);
        pump.RemoveObserver(&observer);
        pump.ScheduleWork();
        pump.ScheduleDelayedWork(std::chrono::steady_clock::now());
        pump.Quit();
    }

    runner->StopAndJoin();
}

TEST(LibuvMessageLoopTest, RunAndQuitDriveRunnerOnCallingThread) {
    auto runner = std::make_shared<HttpTaskRunner>();
    LibuvMessagePump pump(runner);
    pump.ScheduleWork();

    std::thread loop_thread([&pump]() { pump.Run(nullptr); });
    pump.Quit();
    loop_thread.join();
    runner->StopAndJoin();
}

TEST(LibuvMessageLoopTest, InvalidWatcherFailsAndReleases) {
    auto runner = std::make_shared<HttpTaskRunner>();
    ASSERT_TRUE(runner->Start());
    LibuvMessagePump pump(runner);

    auto* watcher = new TestWatcher(-1, false);
    auto destroyed = watcher->destroyed.get_future();
    bool started = true;
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();
    runner->PostTask([&]() {
        started = pump.WatchFileDescriptor(
            watcher, LibuvMessagePump::READ);
        if (!started)
            watcher->CloseAndAutoRelease();
        done->set_value();
    });

    ASSERT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    EXPECT_FALSE(started);
    EXPECT_EQ(std::future_status::ready,
              destroyed.wait_for(std::chrono::seconds(5)));
    runner->StopAndJoin();
}

#ifndef _WIN32
TEST(LibuvMessageLoopTest, SocketWatcherNotifiesObserversAndCloses) {
    int descriptors[2];
    ASSERT_EQ(0, socketpair(AF_UNIX, SOCK_STREAM, 0, descriptors));

    auto runner = std::make_shared<HttpTaskRunner>();
    ASSERT_TRUE(runner->Start());
    LibuvMessagePump pump(runner);
    FakeObserver observer;
    pump.AddObserver(&observer);

    auto* watcher = new TestWatcher(descriptors[0], false);
    auto notified = watcher->notified.get_future();
    auto destroyed = watcher->destroyed.get_future();
    bool watch_started = false;
    auto start_done = std::make_shared<std::promise<void>>();
    auto start_future = start_done->get_future();
    runner->PostTask([&]() {
        watch_started = pump.WatchFileDescriptor(
            watcher, LibuvMessagePump::READ);
        start_done->set_value();
    });
    ASSERT_EQ(std::future_status::ready,
              start_future.wait_for(std::chrono::seconds(5)));
    ASSERT_TRUE(watch_started);

    ASSERT_EQ(1, write(descriptors[1], "x", 1));
    ASSERT_EQ(std::future_status::ready,
              notified.wait_for(std::chrono::seconds(5)));

    runner->PostTask([watcher]() { watcher->CloseAndAutoRelease(); });
    ASSERT_EQ(std::future_status::ready,
              destroyed.wait_for(std::chrono::seconds(5)));

    pump.RemoveObserver(&observer);
    EXPECT_GE(observer.will_count, 1);
    EXPECT_GE(observer.did_count, 1);
    close(descriptors[0]);
    close(descriptors[1]);
    runner->StopAndJoin();
}
#endif

TEST(LibuvMessageLoopTest, UvMessageLoopQueuesTasksAndExposesRunner) {
    auto runner = std::make_shared<HttpTaskRunner>();
    ASSERT_TRUE(runner->Start());

    {
        UvMessageLoop loop(runner);
        EXPECT_EQ(runner, loop.runner());
        EXPECT_EQ(nullptr, UvMessageLoop::current());

        auto done = std::make_shared<std::promise<void>>();
        auto future = done->get_future();
        loop.AddToIncomingQueue([done]() { done->set_value(); });
        EXPECT_EQ(std::future_status::ready,
                  future.wait_for(std::chrono::seconds(5)));

        FakeObserver observer;
        loop.AddIOObserver(&observer);
        loop.RemoveIOObserver(&observer);
        EXPECT_FALSE(loop.WatchFileDescriptor(
            nullptr, LibuvMessagePump::READ));
    }

    runner->StopAndJoin();
}

TEST(LibuvMessageLoopTest, UvMessageLoopCurrentIsSetOnLoopThread) {
    auto runner = std::make_shared<HttpTaskRunner>();
    ASSERT_TRUE(runner->Start());
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();

    runner->PostTask([runner, done]() {
        {
            UvMessageLoop loop(runner);
            EXPECT_EQ(&loop, UvMessageLoop::current());
        }
        done->set_value();
    });

    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    runner->StopAndJoin();
}

TEST(LibuvMessageLoopTest, FactoryCreatesDefaultLoop) {
    UvMessageLoopFactiry factory;
    auto loop = factory.CreateMessageLoop();
    ASSERT_NE(nullptr, loop);
    delete loop;
}

}  // namespace
}  // namespace net
