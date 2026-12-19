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

add_subdirectory(deps/curl EXCLUDE_FROM_ALL)

# OpenSSL is required by the embedded curl configuration and by the TLS test
# server support library.
find_package(OpenSSL REQUIRED)

# Find optional curl dependencies that curl's auto-detection may have found
# These will be linked with curl if they're available
set(minimal_libs OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB)

# On macOS, add necessary frameworks
if(APPLE)
    list(APPEND minimal_libs "-framework CoreFoundation" "-framework SystemConfiguration")
endif()

# Find and add libraries curl was compiled with
# Use full paths since pkg-config might not give us proper targets
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(NGHTTP2_PKG QUIET libnghttp2)
    pkg_check_modules(BROTLI_PKG QUIET libbrotlidec)
    pkg_check_modules(ZSTD_PKG QUIET libzstd)
    pkg_check_modules(LIBIDN2_PKG QUIET libidn2)
endif()

# Add libraries with their full paths
if(NGHTTP2_PKG_FOUND)
    list(APPEND minimal_libs "${NGHTTP2_PKG_LINK_LIBRARIES}")
endif()
if(BROTLI_PKG_FOUND)
    list(APPEND minimal_libs "${BROTLI_PKG_LINK_LIBRARIES}")
endif()
if(ZSTD_PKG_FOUND)
    list(APPEND minimal_libs "${ZSTD_PKG_LINK_LIBRARIES}")
endif()
if(LIBIDN2_PKG_FOUND)
    list(APPEND minimal_libs "${LIBIDN2_PKG_LINK_LIBRARIES}")
endif()

# Try to find threads
find_package(Threads QUIET)
if(Threads_FOUND)
    list(APPEND minimal_libs Threads::Threads)
endif()

# Apply to curl target
if(TARGET libcurl_static)
    set_target_properties(libcurl_static PROPERTIES INTERFACE_LINK_LIBRARIES "${minimal_libs}")
    message(STATUS "Curl link libraries configured: ${minimal_libs}")
endif()

# libuv options for static build without libuv's test suite
option(LIBUV_SHARED_LIBS OFF)             # Static library
option(LIBUV_BUILD_TESTS OFF)             # Disable tests
option(LIBUV_BUILD_BENCH OFF)             # Disable benchmarks

add_subdirectory(deps/libuv EXCLUDE_FROM_ALL)

# Create alias to match pkg-config naming convention used elsewhere
add_library(PkgConfig::LIBUV ALIAS uv)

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
