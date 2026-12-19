#include <gtest/gtest.h>

#include "http_callback_dispatcher.h"
#include "http_task_runner.h"
#include "http_trans_thread.h"

#include <simple_http_client/curl_network_session.h>

#include <memory>

namespace net {
namespace {

TEST(HttpTransThreadTest, StartStopRestartAndNullSessionHandling) {
    auto& transport = HttpTransThread::GetInstance();
    transport.Stop();

    EXPECT_TRUE(transport.Start());
    EXPECT_TRUE(transport.Start());
    ASSERT_NE(nullptr, transport.runner());
    ASSERT_NE(nullptr, transport.callback_dispatcher());

    EXPECT_FALSE(transport.AddSession(nullptr));
    transport.RemoveSession(nullptr);

    auto untracked = std::make_shared<CurlNetworkSession>();
    untracked->OnTransferDone();
    untracked->OnDeregisterd();
    transport.RemoveSession(untracked);

    transport.Stop();
    EXPECT_EQ(nullptr, transport.runner());
    EXPECT_EQ(nullptr, transport.callback_dispatcher());
    transport.Stop();

    EXPECT_TRUE(transport.Start());
    EXPECT_NE(nullptr, transport.runner());
    EXPECT_NE(nullptr, transport.callback_dispatcher());
    transport.Stop();
}

}  // namespace
}  // namespace net
