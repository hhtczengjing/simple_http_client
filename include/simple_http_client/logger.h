// Logger interface for simple_http_client
//
// Provides a pluggable logging interface for integrators.
// The library itself does not perform any logging.
// Integrators can implement this interface and inject it via SetLogger().

#ifndef SIMPLE_HTTP_CLIENT_LOGGER_H_
#define SIMPLE_HTTP_CLIENT_LOGGER_H_

#include <memory>
#include <string>

namespace simple_http_client {

// Log level enumeration
enum class LogLevel {
  TRACE = 0,
  DEBUG = 1,
  INFO = 2,
  WARN = 3,
  ERR = 4,
  CRITICAL = 5,
  OFF = 6
};

// Logger interface
class Logger {
 public:
  virtual ~Logger() = default;

  // Set log level
  virtual void SetLevel(LogLevel level) = 0;

  // Get current log level
  virtual LogLevel GetLevel() const = 0;

  // Log methods
  virtual void Trace(const std::string& message) = 0;
  virtual void Debug(const std::string& message) = 0;
  virtual void Info(const std::string& message) = 0;
  virtual void Warn(const std::string& message) = 0;
  virtual void Error(const std::string& message) = 0;
  virtual void Critical(const std::string& message) = 0;

  // Formatted log methods (printf-style)
  virtual void DebugF(const char* fmt, ...) = 0;
  virtual void InfoF(const char* fmt, ...) = 0;
  virtual void WarnF(const char* fmt, ...) = 0;
  virtual void ErrorF(const char* fmt, ...) = 0;
};

namespace {
// Stub logger that does nothing - used when no logger is set
class StubLogger : public Logger {
 public:
  void SetLevel(LogLevel level) override {}
  LogLevel GetLevel() const override { return LogLevel::OFF; }
  void Trace(const std::string&) override {}
  void Debug(const std::string&) override {}
  void Info(const std::string&) override {}
  void Warn(const std::string&) override {}
  void Error(const std::string&) override {}
  void Critical(const std::string&) override {}
  void DebugF(const char*, ...) override {}
  void InfoF(const char*, ...) override {}
  void WarnF(const char*, ...) override {}
  void ErrorF(const char*, ...) override {}
};

// Global logger instance - starts as nullptr
static std::shared_ptr<Logger> g_logger;
static StubLogger stub_logger;
}  // namespace

// Global logger getter/setter (inline implementations)
inline Logger& GetLogger() {
  if (!g_logger) {
    return stub_logger;
  }
  return *g_logger;
}

inline void SetLogger(std::shared_ptr<Logger> logger) {
  g_logger = logger;
}

// Create default logger - returns nullptr
inline std::shared_ptr<Logger> CreateDefaultLogger(const std::string& = "") {
  return nullptr;
}

}  // namespace simple_http_client

#endif  // SIMPLE_HTTP_CLIENT_LOGGER_H_
