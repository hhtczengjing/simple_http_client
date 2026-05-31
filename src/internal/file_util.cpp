#include "internal/file_util.h"

namespace simple_http_client {
namespace internal {

bool FileExists(const std::string& path) {
    return fs::exists(path);
}

bool CreateDirectory(const std::string& path) {
    try {
        fs::create_directories(path);
        return true;
    } catch (...) {
        return false;
    }
}

bool DeleteFile(const std::string& path) {
    try {
        return fs::remove(path) > 0;
    } catch (...) {
        return false;
    }
}

} // namespace internal
} // namespace simple_http_client
