#include "internal/logger.h"
#include <iostream>
#include <memory>

namespace simple_http_client {
namespace internal {

class DefaultLogger : public Logger {
public:
    void Error(const std::string& message) override {
        std::cerr << "[ERROR] " << message << std::endl;
    }
    void Warning(const std::string& message) override {
        std::cerr << "[WARN] " << message << std::endl;
    }
    void Info(const std::string& message) override {
        std::cout << "[INFO] " << message << std::endl;
    }
    void Debug(const std::string& message) override {
#ifdef DEBUG
        std::cout << "[DEBUG] " << message << std::endl;
#endif
    }
};

static std::shared_ptr<Logger> g_logger = std::make_shared<DefaultLogger>();

std::shared_ptr<Logger> GetLogger() {
    return g_logger;
}

} // namespace internal
} // namespace simple_http_client
