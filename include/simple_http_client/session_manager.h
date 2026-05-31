//
// Unified Session Manager Interface
// Phase 3 of libnetclient migration
//
// This interface provides a unified API for session management across
// different platforms (Windows, macOS, Linux)

#ifndef LIBNETCLIENT_SESSION_MANAGER_H_
#define LIBNETCLIENT_SESSION_MANAGER_H_

#include <memory>

namespace net {

class CurlNetworkSession;

// Abstract interface for unified session management
class ISessionManager {
public:
    virtual ~ISessionManager() = default;

    // Session management operations
    // Add a new session to the manager
    // The manager takes ownership of the session
    virtual void AddSession(std::shared_ptr<CurlNetworkSession> session) = 0;

    // Remove a session from the manager
    // Returns the session for cleanup by caller
    virtual void RemoveSession(CurlNetworkSession* session) = 0;

    // Get the count of running sessions
    virtual int GetRunningSessionCount() const = 0;

    // Lifecycle management
    virtual void Initialize() = 0;
    virtual void Shutdown() = 0;
    virtual bool IsInitialized() const = 0;
};

// Factory function to create appropriate session manager
// message_loop: platform-specific message loop handle
//   - On UV-based platforms: pointer to uv_loop_t
//   - On Windows: pointer to message loop implementation
std::shared_ptr<ISessionManager> CreateSessionManager(
    const std::shared_ptr<void>& message_loop);

} // namespace net

#endif // LIBNETCLIENT_SESSION_MANAGER_H_
