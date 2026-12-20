#include "internal/file_util.h"

#include <cstdio>
#include <sys/stat.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#undef CreateDirectory
#undef DeleteFile
#endif

namespace simple_http_client {
namespace internal {
namespace {

template <typename CharT>
struct FilePathTraits;

#ifndef _WIN32
template <>
struct FilePathTraits<char> {
    static bool IsSeparator(char c) {
        return c == '/';
    }

    static bool IsDirectory(const std::string& path) {
        struct stat info;
        return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
    }

    static bool MakeDirectory(const std::string& path) {
        return mkdir(path.c_str(), 0777) == 0;
    }
};
#else
template <>
struct FilePathTraits<wchar_t> {
    static bool IsSeparator(wchar_t c) {
        return c == L'/' || c == L'\\';
    }

    static bool IsDirectory(const std::wstring& path) {
        const DWORD attributes = GetFileAttributesW(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES &&
               (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    static bool MakeDirectory(const std::wstring& path) {
        return CreateDirectoryW(path.c_str(), nullptr) != 0;
    }
};

std::wstring Utf8ToWide(const std::string& path) {
    if (path.empty()) {
        return std::wstring();
    }

    const int length = MultiByteToWideChar(
        CP_UTF8, 0, path.data(), static_cast<int>(path.size()), nullptr, 0);
    if (length <= 0) {
        return std::wstring();
    }

    std::wstring result(static_cast<size_t>(length), L'\0');
    if (MultiByteToWideChar(
            CP_UTF8, 0, path.data(), static_cast<int>(path.size()),
            &result[0], length) <= 0) {
        return std::wstring();
    }
    return result;
}
#endif

template <typename CharT>
std::basic_string<CharT> ParentPath(
    const std::basic_string<CharT>& path) {
    typedef FilePathTraits<CharT> Traits;
    typedef typename std::basic_string<CharT>::size_type SizeType;

    SizeType pos = path.size();
    bool found_separator = false;
    while (pos > 0) {
        --pos;
        if (Traits::IsSeparator(path[pos])) {
            found_separator = true;
            break;
        }
    }

    if (!found_separator) {
        return std::basic_string<CharT>();
    }
    if (pos == 0) {
        return path.substr(0, 1);
    }
#ifdef _WIN32
    if (pos == 2 && path.size() > 2 && path[1] == L':') {
        // Preserve the slash in drive roots such as C:\.
        return path.substr(0, 3);
    }
#endif
    return path.substr(0, pos);
}

template <typename CharT>
bool CreateDirectoriesImpl(const std::basic_string<CharT>& path);

template <typename CharT>
bool EnsureParentDirectoriesImpl(const std::basic_string<CharT>& path) {
    const std::basic_string<CharT> parent = ParentPath(path);
    if (parent.empty() || parent == path) {
        return true;
    }
    return CreateDirectoriesImpl(parent);
}

template <typename CharT>
bool CreateDirectoriesImpl(const std::basic_string<CharT>& path) {
    typedef FilePathTraits<CharT> Traits;

    if (path.empty()) {
        return false;
    }
    if (Traits::IsDirectory(path)) {
        return true;
    }
    if (!EnsureParentDirectoriesImpl(path)) {
        return false;
    }
    if (Traits::MakeDirectory(path)) {
        return true;
    }
    return Traits::IsDirectory(path);
}

} // namespace

bool FileExists(const std::string& path) {
#ifdef _WIN32
    const std::wstring wide = Utf8ToWide(path);
    if (wide.empty()) {
        return false;
    }
    return GetFileAttributesW(wide.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat info;
    return stat(path.c_str(), &info) == 0;
#endif
}

bool CreateDirectories(const std::string& path) {
#ifdef _WIN32
    const std::wstring wide = Utf8ToWide(path);
    if (wide.empty() && !path.empty()) {
        return false;
    }
    return CreateDirectoriesImpl(wide);
#else
    return CreateDirectoriesImpl(path);
#endif
}

bool EnsureParentDirectories(const std::string& path) {
#ifdef _WIN32
    const std::wstring wide = Utf8ToWide(path);
    if (wide.empty() && !path.empty()) {
        return false;
    }
    return EnsureParentDirectoriesImpl(wide);
#else
    return EnsureParentDirectoriesImpl(path);
#endif
}

bool CreateDirectory(const std::string& path) {
    return CreateDirectories(path);
}

bool DeleteFile(const std::string& path) {
#ifdef _WIN32
    const std::wstring wide = Utf8ToWide(path);
    if (wide.empty()) {
        return false;
    }
    if (FilePathTraits<wchar_t>::IsDirectory(wide)) {
        return RemoveDirectoryW(wide.c_str()) != 0;
    }
    return DeleteFileW(wide.c_str()) != 0;
#else
    return std::remove(path.c_str()) == 0;
#endif
}

#ifdef _WIN32
bool CreateDirectories(const std::wstring& path) {
    return CreateDirectoriesImpl(path);
}

bool EnsureParentDirectories(const std::wstring& path) {
    return EnsureParentDirectoriesImpl(path);
}
#endif

} // namespace internal
} // namespace simple_http_client
