# GoogleTest v1.18 and several test fixtures require C++17. This setting is
# directory-scoped and does not raise the library's public requirement.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Example-based tests that rely on public internet services.
add_executable(dummy_test
    unit/dummy_test.cpp
    examples/simple_get_test.cpp
    examples/simple_post_test.cpp
    examples/download_file_test.cpp
)
target_link_libraries(dummy_test PRIVATE simplehttpclient)
target_include_directories(dummy_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_compile_features(dummy_test PRIVATE cxx_std_17)
add_test(NAME DummyTest COMMAND dummy_test)
set_tests_properties(DummyTest PROPERTIES
    LABELS "external"
    TIMEOUT 180
)

# Placeholder smoke test.
add_executable(integration_test integration_test.cpp)
target_link_libraries(integration_test PRIVATE simplehttpclient)
target_include_directories(integration_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_compile_features(integration_test PRIVATE cxx_std_17)
add_test(NAME IntegrationTest COMMAND integration_test)
set_tests_properties(IntegrationTest PROPERTIES
    LABELS "smoke"
    TIMEOUT 30
)

# Reusable loopback HTTP/1.1 test server and standalone manual test tool.
add_library(http_test_support STATIC
    support/test_http_server.cpp
    support/test_certificate.cpp)
target_include_directories(http_test_support PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_compile_features(http_test_support PUBLIC cxx_std_17)
target_link_libraries(http_test_support PUBLIC
    Threads::Threads OpenSSL::SSL OpenSSL::Crypto)
if(WIN32)
    target_link_libraries(http_test_support PUBLIC ws2_32)
endif()

add_executable(http_test_server support/http_test_server_main.cpp)
target_link_libraries(http_test_server PRIVATE http_test_support)
target_compile_features(http_test_server PRIVATE cxx_std_17)

# Deterministic loopback HTTP coverage for sync/async/manager lifecycles.
add_executable(http_transport_integration_test http_transport_integration_test.cpp)
target_link_libraries(http_transport_integration_test
    PRIVATE simplehttpclient http_test_support)
target_include_directories(http_transport_integration_test PRIVATE
    ${PROJECT_SOURCE_DIR}/include_internal)
target_compile_features(http_transport_integration_test PRIVATE cxx_std_17)
add_test(NAME HttpTransportIntegrationTest COMMAND http_transport_integration_test)
set_tests_properties(HttpTransportIntegrationTest PROPERTIES
    LABELS "integration"
    TIMEOUT 90
)

# GoogleTest is optional for downstream users, but this project's test suite
# requires it. Prefer an installed CONFIG package and fall back to a pinned
# source checkout so CI works consistently across Linux, macOS and Windows.
include(GoogleTest)
find_package(GTest CONFIG QUIET)

if(NOT TARGET GTest::gtest_main)
    message(STATUS "GTest not found - fetching GoogleTest v1.18.0")
    include(FetchContent)

    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()

    set(BUILD_GMOCK ON CACHE BOOL "Build GoogleMock" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "Install GoogleTest" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL
        "Use the same MSVC runtime as the parent project" FORCE)

    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
    )
    FetchContent_MakeAvailable(googletest)
endif()

if(TARGET GTest::gmock)
    set(SIMPLEHTTPCLIENT_GMOCK_TARGET GTest::gmock)
elseif(TARGET gmock)
    set(SIMPLEHTTPCLIENT_GMOCK_TARGET gmock)
else()
    set(SIMPLEHTTPCLIENT_GMOCK_TARGET "")
endif()

function(simplehttpclient_add_gtest target source)
    set(options INTERNAL HTTP_SUPPORT)
    set(one_value_args LABEL TIMEOUT)
    cmake_parse_arguments(TEST_ARG
        "${options}" "${one_value_args}" "" ${ARGN})

    if(NOT TEST_ARG_LABEL)
        set(TEST_ARG_LABEL "unit")
    endif()
    if(NOT TEST_ARG_TIMEOUT)
        set(TEST_ARG_TIMEOUT 60)
    endif()

    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE
        simplehttpclient
        GTest::gtest_main
        ${SIMPLEHTTPCLIENT_GMOCK_TARGET}
    )
    target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/include)
    target_compile_features(${target} PRIVATE cxx_std_17)

    if(TEST_ARG_INTERNAL)
        target_include_directories(${target} PRIVATE
        ${PROJECT_SOURCE_DIR}/include_internal
        ${PROJECT_SOURCE_DIR}/include/internal
        )
    endif()
    if(TEST_ARG_HTTP_SUPPORT)
        target_link_libraries(${target} PRIVATE http_test_support)
    endif()

    set(discover_args DISCOVERY_TIMEOUT 30)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.18")
        list(APPEND discover_args DISCOVERY_MODE PRE_TEST)
    endif()

    gtest_discover_tests(${target}
        ${discover_args}
        PROPERTIES
            LABELS "${TEST_ARG_LABEL}"
            TIMEOUT ${TEST_ARG_TIMEOUT}
    )
endfunction()

simplehttpclient_add_gtest(session_manager_test unit/session_manager_test.cpp)
simplehttpclient_add_gtest(simple_http_client_test unit/simple_http_client_test.cpp)
simplehttpclient_add_gtest(error_handling_test unit/error_handling_test.cpp)
simplehttpclient_add_gtest(network_util_test unit/network_util_test.cpp)
simplehttpclient_add_gtest(api_coverage_test unit/api_coverage_test.cpp)
simplehttpclient_add_gtest(io_buffer_test unit/io_buffer_test.cpp)
simplehttpclient_add_gtest(address_list_test unit/address_list_test.cpp)
simplehttpclient_add_gtest(net_errors_test unit/net_errors_test.cpp)
simplehttpclient_add_gtest(file_util_test unit/file_util_test.cpp INTERNAL)
simplehttpclient_add_gtest(http_operation_test unit/http_operation_test.cpp INTERNAL)
simplehttpclient_add_gtest(curl_http_request_test unit/curl_http_request_test.cpp INTERNAL)
simplehttpclient_add_gtest(http_task_runner_test unit/http_task_runner_test.cpp INTERNAL)
simplehttpclient_add_gtest(libuv_message_loop_test unit/libuv_message_loop_test.cpp INTERNAL)
simplehttpclient_add_gtest(http_trans_thread_test unit/http_trans_thread_test.cpp INTERNAL)
simplehttpclient_add_gtest(curl_manager_integration_test curl_manager_integration_test.cpp
    INTERNAL HTTP_SUPPORT LABEL integration TIMEOUT 120)
simplehttpclient_add_gtest(http_callback_dispatcher_test unit/http_callback_dispatcher_test.cpp INTERNAL)
simplehttpclient_add_gtest(http_api_loopback_test http_api_loopback_test.cpp
    INTERNAL HTTP_SUPPORT LABEL integration TIMEOUT 120)
