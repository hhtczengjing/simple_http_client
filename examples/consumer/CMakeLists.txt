cmake_minimum_required(VERSION 3.16)
project(simple_http_client_consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SIMPLEHTTPCLIENT_CONSUMER_SOURCE_DIR "" CACHE PATH
    "Path to simple_http_client source tree; leave empty to use an installed CMake package")

if(SIMPLEHTTPCLIENT_CONSUMER_SOURCE_DIR)
    get_filename_component(_simplehttpclient_source_dir
        "${SIMPLEHTTPCLIENT_CONSUMER_SOURCE_DIR}" ABSOLUTE
        BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

    set(SIMPLEHTTPCLIENT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(SIMPLEHTTPCLIENT_INSTALL OFF CACHE BOOL "")
    add_subdirectory(
        "${_simplehttpclient_source_dir}"
        "${CMAKE_BINARY_DIR}/simplehttpclient"
    )
    set(_simplehttpclient_target simplehttpclient)
else()
    find_package(simplehttpclient 1.0 CONFIG REQUIRED)
    set(_simplehttpclient_target simplehttpclient::simplehttpclient)
endif()

add_executable(simple_http_client_consumer main.cpp)
target_link_libraries(simple_http_client_consumer PRIVATE ${_simplehttpclient_target})

enable_testing()
add_test(NAME consumer_smoke COMMAND simple_http_client_consumer)
