set(SIMPLEHTTPCLIENT_SOURCES
    core/curl_http_request_base.cpp
    core/curl_http_request.cpp
    core/curl_network_session.cpp
    session/curl_network_session_manager_uv.cpp
    session/session_manager_factory.cpp
    event_loop/libuv_message_loop.cpp
    internal/message_pump.cpp
    base/net_util.cpp
    base/net_errors.cpp
    base/io_buffer.cpp
    base/address_list.cpp
    base/ip_endpoint.cpp
    internal/file_util.cpp
    simple_http_client.cpp
    http_request_sync.cpp
    http_request_async.cpp
)

# Windows version is Windows-specific and not supported on other platforms
if(WIN32)
    list(APPEND SIMPLEHTTPCLIENT_SOURCES session/curl_network_session_manager_win.cpp)
endif()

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
    PRIVATE
        $<$<BOOL:${SIMPLEHTTPCLIENT_WITH_SSL}>:OpenSSL::SSL>
        $<$<BOOL:${SIMPLEHTTPCLIENT_WITH_SSL}>:OpenSSL::Crypto>
)

target_compile_features(simplehttpclient PUBLIC cxx_std_17)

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
