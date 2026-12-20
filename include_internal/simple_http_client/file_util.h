#pragma once
#include <string>

namespace simple_http_client {
namespace internal {

bool FileExists(const std::string& path);
bool CreateDirectory(const std::string& path);
bool CreateDirectories(const std::string& path);
bool EnsureParentDirectories(const std::string& path);
bool DeleteFile(const std::string& path);

#ifdef _WIN32
bool CreateDirectories(const std::wstring& path);
bool EnsureParentDirectories(const std::wstring& path);
#endif

} // namespace internal
} // namespace simple_http_client
