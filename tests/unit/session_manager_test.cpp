//
// Session Manager Integration Tests
// Phase 3 of libnetclient migration

#include <gtest/gtest.h>
#include <memory>
#include <simple_http_client/session_manager.h>
#include <simple_http_client/curl_network_session.h>

namespace net {
namespace {

// Test fixture for session manager tests
class SessionManagerTest : public ::testing::Test {
protected:
    SessionManagerTest() {
        // Create a dummy message loop handle
        message_loop_ = std::make_shared<int>(0);
    }

    std::shared_ptr<int> message_loop_;
};

// Test: Create session manager
TEST_F(SessionManagerTest, CreateSessionManager) {
    auto manager = CreateSessionManager(message_loop_);
    EXPECT_NE(nullptr, manager);
}

// Test: Initialize session manager
TEST_F(SessionManagerTest, InitializeSessionManager) {
    auto manager = CreateSessionManager(message_loop_);
    ASSERT_NE(nullptr, manager);

    EXPECT_FALSE(manager->IsInitialized());
    manager->Initialize();
    EXPECT_TRUE(manager->IsInitialized());
}

// Test: Get running session count - should be 0 initially
TEST_F(SessionManagerTest, GetRunningSessionCount) {
    auto manager = CreateSessionManager(message_loop_);
    ASSERT_NE(nullptr, manager);

    manager->Initialize();
    EXPECT_EQ(0, manager->GetRunningSessionCount());
}

// Test: Shutdown session manager
TEST_F(SessionManagerTest, ShutdownSessionManager) {
    auto manager = CreateSessionManager(message_loop_);
    ASSERT_NE(nullptr, manager);

    manager->Initialize();
    EXPECT_TRUE(manager->IsInitialized());

    manager->Shutdown();
    EXPECT_FALSE(manager->IsInitialized());
}

// Test: Multiple initialize calls are safe
TEST_F(SessionManagerTest, MultipleInitializeCallsSafe) {
    auto manager = CreateSessionManager(message_loop_);
    ASSERT_NE(nullptr, manager);

    manager->Initialize();
    manager->Initialize();  // Should be idempotent
    EXPECT_TRUE(manager->IsInitialized());

    manager->Shutdown();
    manager->Shutdown();  // Should be idempotent
    EXPECT_FALSE(manager->IsInitialized());
}

// Test: Create custom session
class TestSession : public CurlNetworkSession {
public:
    TestSession() : custom_data_(42) {}
    int GetCustomData() const { return custom_data_; }

private:
    int custom_data_;
};

// Test: Add session to manager
TEST_F(SessionManagerTest, AddSessionToManager) {
    auto manager = CreateSessionManager(message_loop_);
    ASSERT_NE(nullptr, manager);

    manager->AddSession(nullptr);
    manager->RemoveSession(nullptr);
    EXPECT_FALSE(manager->IsInitialized());

    auto session = std::make_shared<TestSession>();
    ASSERT_NE(nullptr, session);

    // Adding a session should initialize the manager
    manager->AddSession(session);
    EXPECT_TRUE(manager->IsInitialized());
}

// Test: Remove session from manager
TEST_F(SessionManagerTest, RemoveSessionFromManager) {
    auto manager = CreateSessionManager(message_loop_);
    ASSERT_NE(nullptr, manager);

    auto session = std::make_shared<TestSession>();
    manager->AddSession(session);

    // Remove the session
    manager->RemoveSession(session.get());
    // Manager should still be initialized
    EXPECT_TRUE(manager->IsInitialized());
}

} // namespace
} // namespace net
