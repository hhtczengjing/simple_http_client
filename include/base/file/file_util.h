#pragma once
#include <filesystem>
#include <string>

namespace nbase {

namespace fs = std::filesystem;

inline bool FilePathApartDirectory(const std::string& full_path, std::string& directory) {
    directory = fs::path(full_path).parent_path().string();
    return !directory.empty();
}

inline bool CreateDirectory(const std::string& path) {
    try {
        fs::create_directories(path);
        return true;
    } catch(...) {
        return false;
    }
}

} // namespace nbase
