cmake_minimum_required(VERSION 3.16)
project(simplehttpclient
    VERSION 1.0.0
    LANGUAGES CXX
    DESCRIPTION "Cross-platform C++ HTTP client library based on libcurl and libuv"
    HOMEPAGE_URL "https://github.com/hhtczengjing/simple_http_client"
)

# Set C++ standard globally
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build options
option(SIMPLEHTTPCLIENT_SHARED_LIBS "Build shared libraries instead of static" OFF)
option(SIMPLEHTTPCLIENT_BUILD_TESTS "Build unit tests" ON)
option(SIMPLEHTTPCLIENT_INSTALL "Install targets" ON)
option(ENABLE_SANITIZER "Enable AddressSanitizer/ThreadSanitizer (OFF, ADDRESS, MEMORY, THREAD, UNDEFINED)" OFF)
option(SIMPLEHTTPCLIENT_ENABLE_COVERAGE "Instrument the library and tests for coverage reporting" OFF)

# Set default build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

message(STATUS "simplehttpclient v${CMAKE_PROJECT_VERSION} - ${CMAKE_BUILD_TYPE} build")

# Sanitizer configuration
if(ENABLE_SANITIZER)
    message(STATUS "Sanitizer enabled: ${ENABLE_SANITIZER}")

    if(ENABLE_SANITIZER STREQUAL "ADDRESS")
        # AddressSanitizer (memory safety)
        if(MSVC)
            message(FATAL_ERROR "AddressSanitizer is not supported with MSVC")
        endif()
        add_compile_options(-fsanitize=address -fsanitize=undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address -fsanitize=undefined)
        message(STATUS "  - Enabled: AddressSanitizer + UndefinedBehaviorSanitizer")

    elseif(ENABLE_SANITIZER STREQUAL "MEMORY")
        # MemorySanitizer (uninitialized memory)
        if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            message(FATAL_ERROR "MemorySanitizer requires Clang")
        endif()
        add_compile_options(-fsanitize=memory -fno-omit-frame-pointer)
        add_link_options(-fsanitize=memory)
        message(STATUS "  - Enabled: MemorySanitizer")

    elseif(ENABLE_SANITIZER STREQUAL "THREAD")
        # ThreadSanitizer (data races)
        if(MSVC)
            message(FATAL_ERROR "ThreadSanitizer is not supported with MSVC")
        endif()
        add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
        add_link_options(-fsanitize=thread)
        message(STATUS "  - Enabled: ThreadSanitizer")

    elseif(ENABLE_SANITIZER STREQUAL "UNDEFINED")
        # UndefinedBehaviorSanitizer only
        add_compile_options(-fsanitize=undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=undefined)
        message(STATUS "  - Enabled: UndefinedBehaviorSanitizer")

    else()
        message(WARNING "Unknown sanitizer: ${ENABLE_SANITIZER}")
    endif()

    # Add sanitizer flags for all configurations
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -O1")  # Keep debug info, minimal optimization
    message(STATUS "  - Debug symbols enabled (-g)")
    message(STATUS "  - Minimal optimization (-O1) for better error reporting")
endif()

# Build curl and libuv from embedded source
# curl options for static build without curl's test suite
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)             # Static library
set(BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)              # Enable static build
set(CURL_USE_OPENSSL ON CACHE BOOL "" FORCE)               # Use OpenSSL for SSL/TLS
set(CURL_ZLIB ON CACHE BOOL "" FORCE)                      # Enable zlib compression
set(CURL_DISABLE_TESTS ON CACHE BOOL "" FORCE)             # Disable curl's test suite
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)                 # Disable curl's CMake test configuration
# Disable optional dependencies that may not be available on all systems
set(CURL_USE_BROTLI OFF CACHE BOOL "" FORCE)               # Disable brotli compression
set(CURL_USE_ZSTD OFF CACHE BOOL "" FORCE)                 # Disable zstd compression
set(CURL_USE_NGHTTP2 OFF CACHE BOOL "" FORCE)              # Disable HTTP/2
set(CURL_USE_NGHTTP3 OFF CACHE BOOL "" FORCE)              # Disable HTTP/3
set(CURL_DISABLE_LDAP ON CACHE BOOL "" FORCE)              # Disable LDAP
set(CURL_USE_IDN OFF CACHE BOOL "" FORCE)                  # Disable IDN support
set(CURL_USE_LIBIDN2 OFF CACHE BOOL "" FORCE)              # Disable international domain names
set(CURL_USE_LIBPSL OFF CACHE BOOL "" FORCE)               # Disable Public Suffix List
set(CURL_USE_NGTCP2 OFF CACHE BOOL "" FORCE)               # Disable QUIC support
set(CURL_USE_QUICHE OFF CACHE BOOL "" FORCE)               # Disable alternative QUIC
set(CURL_USE_GSASL OFF CACHE BOOL "" FORCE)                # Disable simple auth
set(CURL_USE_LIBSSH2 OFF CACHE BOOL "" FORCE)              # Disable libssh2 support

# Find dependencies used by both curl and the tests at parent scope so their
# imported targets are visible to every subdirectory.
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# Keep curl's own transitive link interface intact: it records the platform
# libraries (for example ws2_32, bcrypt and crypt32 on Windows) along with
# OpenSSL and zlib.
add_subdirectory(deps/curl EXCLUDE_FROM_ALL)

# Some of curl's dependency find modules emit bare library names without a
# search path. Propagate the pkg-config library directories so static consumers
# can resolve them (notably for Homebrew-installed optional dependencies).
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND AND TARGET libcurl_static)
    foreach(_curl_pkg_module IN ITEMS libnghttp2 libbrotlidec libzstd libidn2)
        pkg_check_modules(_curl_pkg QUIET "${_curl_pkg_module}")
        if(_curl_pkg_FOUND)
            list(APPEND _curl_pkg_library_dirs ${_curl_pkg_LIBRARY_DIRS})
        endif()
    endforeach()

    if(_curl_pkg_library_dirs)
        list(REMOVE_DUPLICATES _curl_pkg_library_dirs)
        set_property(TARGET libcurl_static APPEND PROPERTY
            INTERFACE_LINK_DIRECTORIES "${_curl_pkg_library_dirs}")
    endif()
endif()

# libuv options for static build without libuv's test suite
option(LIBUV_SHARED_LIBS "Build shared libuv instead of static" OFF)
set(LIBUV_BUILD_SHARED ${LIBUV_SHARED_LIBS} CACHE BOOL "" FORCE)
option(LIBUV_BUILD_TESTS OFF)             # Disable tests
option(LIBUV_BUILD_BENCH OFF)             # Disable benchmarks

add_subdirectory(deps/libuv EXCLUDE_FROM_ALL)

# Create alias to match pkg-config naming convention used elsewhere
if(LIBUV_SHARED_LIBS)
    add_library(PkgConfig::LIBUV ALIAS uv)
else()
    # Link the static target so Windows test executables do not require uv.dll
    # to be copied into every executable directory.
    add_library(PkgConfig::LIBUV ALIAS uv_a)
endif()

# windows.h defines min/max as macros, which breaks std::min, std::max and
# numeric_limits<T>::max() in first-party code. The bundled dependencies above
# have already been configured and do not inherit this directory definition.
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

# Add main library source directory
add_subdirectory(src)

# Add tests
if(SIMPLEHTTPCLIENT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Print configuration summary
message(STATUS "")
message(STATUS "simplehttpclient Configuration Summary:")
message(STATUS "  Version:          ${CMAKE_PROJECT_VERSION}")
message(STATUS "  Build Type:       ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ Standard:     ${CMAKE_CXX_STANDARD}")
message(STATUS "  Shared Libraries: ${SIMPLEHTTPCLIENT_SHARED_LIBS}")
message(STATUS "  Build Tests:      ${SIMPLEHTTPCLIENT_BUILD_TESTS}")
message(STATUS "  Install:          ${SIMPLEHTTPCLIENT_INSTALL}")
message(STATUS "")
message(STATUS "Dependencies:")
message(STATUS "  curl:             Embedded (from source)")
message(STATUS "  libuv:            Embedded (from source)")
message(STATUS "")
