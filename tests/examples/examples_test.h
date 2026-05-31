// Example tests header file
// Contains declarations for all example-based tests

#pragma once

namespace examples {

/**
 * Test performing a simple GET request
 * @return 0 on success, 1 on failure
 */
int TestSimpleGet();

/**
 * Test performing a POST request with parameters
 * @return 0 on success, 1 on failure
 */
int TestSimplePost();

/**
 * Test downloading a file from a URL
 * @return 0 on success, 1 on failure
 */
int TestDownloadFile();

} // namespace examples
