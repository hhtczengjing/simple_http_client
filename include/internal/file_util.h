#pragma once
#include <filesystem>
#include <string>

namespace simple_http_client {
namespace internal {

namespace fs = std::filesystem;

bool FileExists(const std::string& path);
bool CreateDirectory(const std::string& path);
bool DeleteFile(const std::string& path);

} // namespace internal
} // namespace simple_http_client
