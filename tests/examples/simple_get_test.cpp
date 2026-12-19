// Simple GET request example test
// This example demonstrates how to perform a basic HTTP GET request

#include <simple_http_client/simple_http_client.h>
#include <iostream>
#include <string>
#include <algorithm>

namespace examples {

/**
 * Test performing a simple GET request
 * @return 0 on success, 1 on failure
 */
int TestSimpleGet() {
    try {
        std::cout << "Testing: Simple GET request..." << std::endl;

        // Perform a simple GET request
        std::string response = simple_http_client::SimpleHttpClient::Get(
            "https://httpbin.org/get");

        std::cout << "  ✓ GET request successful!" << std::endl;
        std::cout << "  ✓ Response body size: " << response.size() << " bytes" << std::endl;
        std::cout << "  ✓ Response (first 100 chars):" << std::endl;
        std::cout << "    " << response.substr(0, std::min(size_t(100), response.size())) << "..." << std::endl;

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "  ✗ Error: " << e.what() << std::endl;
        return 1;
    }
}

} // namespace examples
