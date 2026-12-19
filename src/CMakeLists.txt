set(SIMPLEHTTPCLIENT_SOURCES
    core/curl_http_request_base.cpp
    core/curl_http_request.cpp
    core/curl_network_session.cpp
    session/curl_network_session_manager_uv.cpp
    session/session_manager_factory.cpp
    session/http_trans_thread.cpp
    event_loop/libuv_message_loop.cpp
    event_loop/http_task_runner.cpp
    base/net_util.cpp
    base/net_errors.cpp
    base/io_buffer.cpp
    base/address_list.cpp
    base/ip_endpoint.cpp
    internal/file_util.cpp
    internal/http_callback_dispatcher.cpp
    simple_http_client.cpp
    http_operation.cpp
    http_request_sync.cpp
    http_request_async.cpp
)

# The UV session manager is used on every supported platform. The legacy
# curl_network_session_manager_win.cpp depends on the unavailable NBase thread
# layer and is intentionally not part of the build.

if(SIMPLEHTTPCLIENT_SHARED_LIBS)
    add_library(simplehttpclient SHARED ${SIMPLEHTTPCLIENT_SOURCES})
    target_compile_definitions(simplehttpclient PRIVATE SIMPLEHTTPCLIENT_EXPORTS)
else()
    add_library(simplehttpclient STATIC ${SIMPLEHTTPCLIENT_SOURCES})
endif()

target_include_directories(simplehttpclient
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../include_internal
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(simplehttpclient
    PUBLIC
        CURL::libcurl
        PkgConfig::LIBUV
        Threads::Threads
    PRIVATE
        $<$<BOOL:${SIMPLEHTTPCLIENT_WITH_SSL}>:OpenSSL::SSL>
        $<$<BOOL:${SIMPLEHTTPCLIENT_WITH_SSL}>:OpenSSL::Crypto>
)

target_compile_features(simplehttpclient PUBLIC cxx_std_17)

if(SIMPLEHTTPCLIENT_ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR "Coverage instrumentation requires GCC or Clang")
    endif()
    target_compile_options(simplehttpclient PUBLIC --coverage -O0 -g)
    target_link_options(simplehttpclient PUBLIC --coverage)
endif()

if(MSVC)
    target_compile_options(simplehttpclient PRIVATE /W4)
else()
    target_compile_options(simplehttpclient PRIVATE -Wall -Wextra)
endif()

install(TARGETS simplehttpclient
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)
