// Dummy test that runs example-based tests
// This test demonstrates the simplehttpclient API with real-world examples

#include "../examples/examples_test.h"
#include <iostream>
#include <iomanip>

int main() {
    std::cout << "=" << std::string(78, '=') << "=" << std::endl;
    std::cout << "  simplehttpclient - Example Tests" << std::endl;
    std::cout << "=" << std::string(78, '=') << "=" << std::endl;
    std::cout << std::endl;

    int passed = 0;
    int failed = 0;
    int total = 0;

    // Test 1: Simple GET request
    std::cout << "[Test 1/3] Testing Simple GET Request" << std::endl;
    std::cout << "-" << std::string(78, '-') << "-" << std::endl;
    total++;
    if (examples::TestSimpleGet() == 0) {
        std::cout << "✓ PASSED: Simple GET request test" << std::endl;
        passed++;
    } else {
        std::cout << "✗ FAILED: Simple GET request test" << std::endl;
        failed++;
    }
    std::cout << std::endl;

    // Test 2: Simple POST request
    std::cout << "[Test 2/3] Testing Simple POST Request" << std::endl;
    std::cout << "-" << std::string(78, '-') << "-" << std::endl;
    total++;
    if (examples::TestSimplePost() == 0) {
        std::cout << "✓ PASSED: Simple POST request test" << std::endl;
        passed++;
    } else {
        std::cout << "✗ FAILED: Simple POST request test" << std::endl;
        failed++;
    }
    std::cout << std::endl;

    // Test 3: File download
    std::cout << "[Test 3/3] Testing File Download" << std::endl;
    std::cout << "-" << std::string(78, '-') << "-" << std::endl;
    total++;
    if (examples::TestDownloadFile() == 0) {
        std::cout << "✓ PASSED: File download test" << std::endl;
        passed++;
    } else {
        std::cout << "✗ FAILED: File download test" << std::endl;
        failed++;
    }
    std::cout << std::endl;

    // Summary
    std::cout << "=" << std::string(78, '=') << "=" << std::endl;
    std::cout << "Test Summary:" << std::endl;
    std::cout << "  Total:  " << std::setw(2) << total << std::endl;
    std::cout << "  Passed: " << std::setw(2) << passed << " ✓" << std::endl;
    std::cout << "  Failed: " << std::setw(2) << failed << " ✗" << std::endl;
    std::cout << "=" << std::string(78, '=') << "=" << std::endl;

    return (failed == 0) ? 0 : 1;
}
