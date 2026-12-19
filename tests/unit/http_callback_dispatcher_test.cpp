#include <gtest/gtest.h>

#include "http_callback_dispatcher.h"

#include <future>
#include <memory>
#include <stdexcept>
#include <vector>

namespace net {
namespace {

TEST(HttpCallbackDispatcherTest, DeliversCallbacksInOrderAndContainsExceptions) {
    HttpCallbackDispatcher dispatcher;
    std::vector<int> order;
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();

    dispatcher.Post(nullptr);
    dispatcher.Post([&order]() { order.push_back(1); });
    dispatcher.Post([]() { throw std::runtime_error("expected"); });
    dispatcher.Post([&order, done]() {
        order.push_back(2);
        done->set_value();
    });

    ASSERT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(5)));
    EXPECT_EQ((std::vector<int>{1, 2}), order);
}

TEST(HttpCallbackDispatcherTest, StopDrainsQueueAndRejectsLaterPosts) {
    auto done = std::make_shared<std::promise<void>>();
    auto future = done->get_future();
    {
        HttpCallbackDispatcher dispatcher;
        dispatcher.Post([done]() { done->set_value(); });
        dispatcher.Stop();
        dispatcher.Stop();
        dispatcher.Post([]() { FAIL() << "post after stop was accepted"; });
    }
    EXPECT_EQ(std::future_status::ready,
              future.wait_for(std::chrono::seconds(0)));
}

TEST(HttpCallbackDispatcherTest, StopFromCallbackDefersJoin) {
    HttpCallbackDispatcher dispatcher;
    auto stopped = std::make_shared<std::promise<void>>();
    auto stopped_future = stopped->get_future();

    dispatcher.Post([&dispatcher, stopped]() {
        dispatcher.Stop();
        stopped->set_value();
    });

    ASSERT_EQ(std::future_status::ready,
              stopped_future.wait_for(std::chrono::seconds(5)));
    dispatcher.Stop();
}

}  // namespace
}  // namespace net
