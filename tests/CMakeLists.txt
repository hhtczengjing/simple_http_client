# Tests placeholder - always built
# dummy_test now includes example-based tests
add_executable(dummy_test
    unit/dummy_test.cpp
    examples/simple_get_test.cpp
    examples/simple_post_test.cpp
    examples/download_file_test.cpp
)
target_link_libraries(dummy_test PRIVATE simplehttpclient)
target_include_directories(dummy_test PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_compile_features(dummy_test PRIVATE cxx_std_17)
add_test(NAME DummyTest COMMAND dummy_test)

# Integration test - no GTest required
add_executable(integration_test integration_test.cpp)
target_link_libraries(integration_test PRIVATE simplehttpclient)
target_include_directories(integration_test PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_compile_features(integration_test PRIVATE cxx_std_17)
add_test(NAME IntegrationTest COMMAND integration_test)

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
    ${CMAKE_SOURCE_DIR}/include_internal)
target_compile_features(http_transport_integration_test PRIVATE cxx_std_17)
add_test(NAME HttpTransportIntegrationTest COMMAND http_transport_integration_test)
set_tests_properties(HttpTransportIntegrationTest PROPERTIES TIMEOUT 90)

# Enable testing
enable_testing()

# Find GTest
include(FindPkgConfig)
pkg_check_modules(GTEST IMPORTED_TARGET gtest_main gtest)

if(GTEST_FOUND)
    message(STATUS "GTest found - building GTest-based tests")

    # Session manager tests
    add_executable(session_manager_test unit/session_manager_test.cpp)
    target_link_libraries(session_manager_test
        PRIVATE
            simplehttpclient
            PkgConfig::GTEST
    )
    target_compile_features(session_manager_test PRIVATE cxx_std_17)
    add_test(NAME SessionManagerTest COMMAND session_manager_test)

    # Simple HTTP Client tests
    add_executable(simple_http_client_test unit/simple_http_client_test.cpp)
    target_link_libraries(simple_http_client_test
        PRIVATE
            simplehttpclient
            PkgConfig::GTEST
    )
    target_compile_features(simple_http_client_test PRIVATE cxx_std_17)
    add_test(NAME SimpleHttpClientTest COMMAND simple_http_client_test)

    # Error handling tests
    add_executable(error_handling_test unit/error_handling_test.cpp)
    target_link_libraries(error_handling_test
        PRIVATE
            simplehttpclient
            PkgConfig::GTEST
    )
    target_compile_features(error_handling_test PRIVATE cxx_std_17)
    add_test(NAME ErrorHandlingTest COMMAND error_handling_test)

    # Network utilities tests
    add_executable(network_util_test unit/network_util_test.cpp)
    target_link_libraries(network_util_test
        PRIVATE
            simplehttpclient
            PkgConfig::GTEST
    )
    target_compile_features(network_util_test PRIVATE cxx_std_17)
    add_test(NAME NetworkUtilTest COMMAND network_util_test)

    # API coverage tests
    add_executable(api_coverage_test unit/api_coverage_test.cpp)
    target_link_libraries(api_coverage_test
        PRIVATE
            simplehttpclient
            PkgConfig::GTEST
    )
    target_compile_features(api_coverage_test PRIVATE cxx_std_17)
    add_test(NAME APICoverageTest COMMAND api_coverage_test)

else()
    message(STATUS "GTest not found - GTest-based tests will not be built")
    message(STATUS "To build full test suite, install Google Test:")
    message(STATUS "  macOS: brew install googletest")
    message(STATUS "  Ubuntu: sudo apt-get install libgtest-dev")
endif()
