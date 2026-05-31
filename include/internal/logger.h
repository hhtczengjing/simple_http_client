#pragma once
#include <string>
#include <memory>

namespace simple_http_client {
namespace internal {

class Logger {
public:
    virtual ~Logger() = default;
    virtual void Error(const std::string& message) = 0;
    virtual void Warning(const std::string& message) = 0;
    virtual void Info(const std::string& message) = 0;
    virtual void Debug(const std::string& message) = 0;
};

std::shared_ptr<Logger> GetLogger();

} // namespace internal
} // namespace simple_http_client
