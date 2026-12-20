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
)

target_compile_features(simplehttpclient PUBLIC cxx_std_11)

if(SIMPLEHTTPCLIENT_SHARED_LIBS AND WIN32)
    # The public API does not consistently carry __declspec(dllexport) yet.
    # Let CMake generate the export definition file for the Windows DLL.
    set_target_properties(simplehttpclient PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

if(SIMPLEHTTPCLIENT_SHARED_LIBS)
    # Static curl/libuv objects must be PIC when linked into a shared library
    # on platforms such as Linux.
    set_target_properties(simplehttpclient PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(TARGET libcurl_static)
        set_target_properties(libcurl_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endif()
    if(TARGET uv_a)
        set_target_properties(uv_a PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endif()
endif()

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

if(SIMPLEHTTPCLIENT_INSTALL)
    include(CMakePackageConfigHelpers)

    # The bundled curl/libuv targets are part of the same export set so that
    # static consumers receive their complete link interface. Their headers
    # are installed below as well because advanced public headers expose curl
    # and libuv types.
    set(_simplehttpclient_bundled_targets "")
    if(TARGET libcurl_static)
        list(APPEND _simplehttpclient_bundled_targets libcurl_static)
    elseif(TARGET libcurl_shared)
        list(APPEND _simplehttpclient_bundled_targets libcurl_shared)
    endif()
    if(LIBUV_SHARED_LIBS AND TARGET uv)
        list(APPEND _simplehttpclient_bundled_targets uv)
    elseif(TARGET uv_a)
        list(APPEND _simplehttpclient_bundled_targets uv_a)
    endif()

    set(SIMPLEHTTPCLIENT_CMAKE_INSTALL_DIR
        "${CMAKE_INSTALL_LIBDIR}/cmake/simplehttpclient")

    install(TARGETS simplehttpclient ${_simplehttpclient_bundled_targets}
        EXPORT simplehttpclientTargets
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )

    # Keep the complete public include tree for the compatibility and advanced
    # headers. The simple API only needs simple_http_client/simple_http_client.h
    # and http_response.h.
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        PATTERN ".DS_Store" EXCLUDE
    )
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/deps/curl/include/curl"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h"
        PATTERN ".DS_Store" EXCLUDE
    )
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/deps/libuv/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h"
        PATTERN ".DS_Store" EXCLUDE
    )

    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}"
    )
    install(FILES "${PROJECT_SOURCE_DIR}/deps/curl/LICENSES/curl.txt"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}/third_party"
        RENAME "curl-LICENSE.txt"
    )
    install(FILES
            "${PROJECT_SOURCE_DIR}/deps/libuv/LICENSE"
            "${PROJECT_SOURCE_DIR}/deps/libuv/LICENSE-extra"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}/third_party"
    )

    install(EXPORT simplehttpclientTargets
        FILE simplehttpclientTargets.cmake
        NAMESPACE simplehttpclient::
        DESTINATION "${SIMPLEHTTPCLIENT_CMAKE_INSTALL_DIR}"
    )

    configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/cmake/simplehttpclientConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/simplehttpclientConfig.cmake"
        INSTALL_DESTINATION "${SIMPLEHTTPCLIENT_CMAKE_INSTALL_DIR}"
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/simplehttpclientConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
            "${CMAKE_CURRENT_BINARY_DIR}/simplehttpclientConfig.cmake"
            "${CMAKE_CURRENT_BINARY_DIR}/simplehttpclientConfigVersion.cmake"
        DESTINATION "${SIMPLEHTTPCLIENT_CMAKE_INSTALL_DIR}"
    )
endif()
