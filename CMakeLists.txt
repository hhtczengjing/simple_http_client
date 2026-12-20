cmake_minimum_required(VERSION 3.16)
project(simplehttpclient
    VERSION 1.0.0
    LANGUAGES CXX
    DESCRIPTION "Cross-platform C++ HTTP client library based on libcurl and libuv"
    HOMEPAGE_URL "https://github.com/hhtczengjing/simple_http_client"
)

include(GNUInstallDirs)

# The library public API and implementation target C++11. The tests directory
# raises the standard to C++17 for GoogleTest and filesystem-based tests.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# When included with add_subdirectory(), do not build tests or add install
# rules by default. Standalone builds retain the historical defaults.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(SIMPLEHTTPCLIENT_IS_TOP_LEVEL ON)
else()
    set(SIMPLEHTTPCLIENT_IS_TOP_LEVEL OFF)
endif()

# Build options
option(SIMPLEHTTPCLIENT_SHARED_LIBS "Build shared libraries instead of static" OFF)
option(SIMPLEHTTPCLIENT_BUILD_TESTS "Build unit tests" ${SIMPLEHTTPCLIENT_IS_TOP_LEVEL})
option(SIMPLEHTTPCLIENT_INSTALL "Install targets and public headers" ${SIMPLEHTTPCLIENT_IS_TOP_LEVEL})
option(ENABLE_SANITIZER "Enable AddressSanitizer/ThreadSanitizer (OFF, ADDRESS, MEMORY, THREAD, UNDEFINED)" OFF)
option(SIMPLEHTTPCLIENT_ENABLE_COVERAGE "Instrument the library and tests for coverage reporting" OFF)

# Set default build type for standalone builds only. A parent project controls
# CMAKE_BUILD_TYPE when this library is added with add_subdirectory().
if(NOT CMAKE_BUILD_TYPE AND SIMPLEHTTPCLIENT_IS_TOP_LEVEL)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

message(STATUS "simplehttpclient v${PROJECT_VERSION} - ${CMAKE_BUILD_TYPE} build")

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

if(NOT EXISTS "${PROJECT_SOURCE_DIR}/deps/curl/CMakeLists.txt")
    message(FATAL_ERROR
        "Bundled curl sources are missing at deps/curl. Run "
        "'bash scripts/fetch-dependencies.sh' from the simple_http_client root.")
endif()
if(NOT EXISTS "${PROJECT_SOURCE_DIR}/deps/libuv/CMakeLists.txt")
    message(FATAL_ERROR
        "Bundled libuv sources are missing at deps/libuv. Run "
        "'bash scripts/fetch-dependencies.sh' from the simple_http_client root.")
endif()

# curl and libuv contain cmake_minimum_required() versions that select OLD
# behavior for option()/set(CACHE). On a fresh build they can clear ordinary
# variables passed from this parent scope. Set both normal and cache values,
# remember the caller's cache entries, and restore them after configuring the
# bundled dependencies. This keeps deterministic feature detection without
# permanently changing the parent project's cache.
set(_simplehttpclient_dependency_cache_variables
    BUILD_SHARED_LIBS
    BUILD_STATIC_LIBS
    BUILD_TESTING
    CURL_USE_OPENSSL
    CURL_ZLIB
    CURL_BROTLI
    CURL_ZSTD
    USE_NGHTTP2
    USE_NGTCP2
    USE_QUICHE
    CURL_DISABLE_LDAP
    USE_LIBIDN2
    CURL_USE_LIBPSL
    CURL_USE_GSASL
    CURL_USE_LIBSSH2
    LIBUV_BUILD_SHARED
    LIBUV_BUILD_TESTS
    LIBUV_BUILD_BENCH
)

foreach(_variable IN LISTS _simplehttpclient_dependency_cache_variables)
    set(_simplehttpclient_had_cache_${_variable} FALSE)
    if(DEFINED CACHE{${_variable}})
        set(_simplehttpclient_had_cache_${_variable} TRUE)
        set(_simplehttpclient_saved_value_${_variable} "$CACHE{${_variable}}")
        get_property(_saved_type CACHE "${_variable}" PROPERTY TYPE)
        get_property(_saved_help CACHE "${_variable}" PROPERTY HELPSTRING)
        get_property(_saved_strings CACHE "${_variable}" PROPERTY STRINGS)
        get_property(_saved_advanced CACHE "${_variable}" PROPERTY ADVANCED)
        set(_simplehttpclient_saved_type_${_variable} "${_saved_type}")
        set(_simplehttpclient_saved_help_${_variable} "${_saved_help}")
        set(_simplehttpclient_saved_strings_${_variable} "${_saved_strings}")
        set(_simplehttpclient_saved_advanced_${_variable} "${_saved_advanced}")
    endif()
endforeach()

function(_simplehttpclient_force_dependency_option name value)
    set(${name} "${value}" PARENT_SCOPE)
    set(${name} "${value}" CACHE BOOL
        "Temporary simplehttpclient bundled dependency configuration" FORCE)
endfunction()

option(LIBUV_SHARED_LIBS "Build shared libuv instead of static" OFF)

_simplehttpclient_force_dependency_option(BUILD_SHARED_LIBS OFF)
_simplehttpclient_force_dependency_option(BUILD_STATIC_LIBS ON)
_simplehttpclient_force_dependency_option(BUILD_TESTING OFF)
_simplehttpclient_force_dependency_option(CURL_USE_OPENSSL ON)
_simplehttpclient_force_dependency_option(CURL_ZLIB ON)
_simplehttpclient_force_dependency_option(CURL_BROTLI OFF)
_simplehttpclient_force_dependency_option(CURL_ZSTD OFF)
_simplehttpclient_force_dependency_option(USE_NGHTTP2 OFF)
_simplehttpclient_force_dependency_option(USE_NGTCP2 OFF)
_simplehttpclient_force_dependency_option(USE_QUICHE OFF)
_simplehttpclient_force_dependency_option(CURL_DISABLE_LDAP ON)
_simplehttpclient_force_dependency_option(USE_LIBIDN2 OFF)
_simplehttpclient_force_dependency_option(CURL_USE_LIBPSL OFF)
_simplehttpclient_force_dependency_option(CURL_USE_GSASL OFF)
_simplehttpclient_force_dependency_option(CURL_USE_LIBSSH2 OFF)
_simplehttpclient_force_dependency_option(LIBUV_BUILD_TESTS OFF)
_simplehttpclient_force_dependency_option(LIBUV_BUILD_BENCH OFF)
if(LIBUV_SHARED_LIBS)
    _simplehttpclient_force_dependency_option(LIBUV_BUILD_SHARED ON)
else()
    _simplehttpclient_force_dependency_option(LIBUV_BUILD_SHARED OFF)
endif()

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
        # Do not leak search paths for optional curl features that are disabled
        # into installed CMake exports.
        if(_curl_pkg_module STREQUAL "libnghttp2" AND NOT USE_NGHTTP2)
            continue()
        elseif(_curl_pkg_module STREQUAL "libbrotlidec" AND NOT CURL_BROTLI)
            continue()
        elseif(_curl_pkg_module STREQUAL "libzstd" AND NOT CURL_ZSTD)
            continue()
        elseif(_curl_pkg_module STREQUAL "libidn2" AND NOT USE_LIBIDN2)
            continue()
        endif()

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

add_subdirectory(deps/libuv EXCLUDE_FROM_ALL)

foreach(_variable IN LISTS _simplehttpclient_dependency_cache_variables)
    unset(${_variable})
    if(_simplehttpclient_had_cache_${_variable})
        if(NOT _simplehttpclient_saved_type_${_variable})
            set(_simplehttpclient_saved_type_${_variable} UNINITIALIZED)
        endif()
        set(${_variable} "${_simplehttpclient_saved_value_${_variable}}"
            CACHE "${_simplehttpclient_saved_type_${_variable}}"
            "${_simplehttpclient_saved_help_${_variable}}" FORCE)
        if(_simplehttpclient_saved_strings_${_variable})
            set_property(CACHE "${_variable}" PROPERTY STRINGS
                "${_simplehttpclient_saved_strings_${_variable}}")
        endif()
        if(_simplehttpclient_saved_advanced_${_variable})
            mark_as_advanced(${_variable})
        endif()
    else()
        unset(${_variable} CACHE)
    endif()

    unset(_simplehttpclient_had_cache_${_variable})
    unset(_simplehttpclient_saved_value_${_variable})
    unset(_simplehttpclient_saved_type_${_variable})
    unset(_simplehttpclient_saved_help_${_variable})
    unset(_simplehttpclient_saved_strings_${_variable})
    unset(_simplehttpclient_saved_advanced_${_variable})
endforeach()
unset(_variable)
unset(_saved_type)
unset(_saved_help)
unset(_saved_strings)
unset(_saved_advanced)
unset(_simplehttpclient_dependency_cache_variables)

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
message(STATUS "  Version:          ${PROJECT_VERSION}")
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
