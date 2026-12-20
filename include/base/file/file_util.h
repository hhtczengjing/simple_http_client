#pragma once
#include "internal/file_util.h"

#include <string>

namespace nbase {

inline bool FilePathApartDirectory(const std::string& full_path, std::string& directory) {
#ifdef _WIN32
    const std::string::size_type pos = full_path.find_last_of("/\\");
#else
    const std::string::size_type pos = full_path.find_last_of('/');
#endif
    if (pos == std::string::npos) {
        directory.clear();
        return false;
    }
    if (pos == 0) {
        directory = full_path.substr(0, 1);
    } else if (pos == 2 && full_path.size() > 2 && full_path[1] == ':') {
        // Keep the separator in a drive root such as C:\.
        directory = full_path.substr(0, 3);
    } else {
        directory = full_path.substr(0, pos);
    }
    return !directory.empty();
}

inline bool CreateDirectory(const std::string& path) {
    return simple_http_client::internal::CreateDirectories(path);
}

} // namespace nbase
