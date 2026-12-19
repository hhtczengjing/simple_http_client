// Simple POST request example test
// This example demonstrates how to perform an HTTP POST request with parameters

#include <simple_http_client/simple_http_client.h>
#include <algorithm>
#include <iostream>
#include <string>
#include <map>

namespace examples {

/**
 * Test performing a POST request with parameters
 * @return 0 on success, 1 on failure
 */
int TestSimplePost() {
    try {
        std::cout << "Testing: Simple POST request..." << std::endl;

        // Create parameters for the POST request
        std::map<std::string, std::string> params;
        params["key1"] = "value1";
        params["key2"] = "value2";
        params["name"] = "example";

        // Perform POST request
        std::string response = simple_http_client::SimpleHttpClient::Post(
            "https://httpbin.org/post", params);

        std::cout << "  ✓ POST request successful!" << std::endl;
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
