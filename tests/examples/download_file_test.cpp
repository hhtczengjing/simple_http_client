// File download example test
// This example demonstrates how to download a file from a URL

#include <simple_http_client/simple_http_client.h>
#include <iostream>
#include <string>
#include <filesystem>

namespace examples {

/**
 * Test downloading a file from a URL
 * @return 0 on success, 1 on failure
 */
int TestDownloadFile() {
    try {
        std::cout << "Testing: File download..." << std::endl;

        // Create a temporary file path for the download
        std::string save_path = "/tmp/test_downloaded_image.png";

        std::cout << "  Downloading file from https://httpbin.org/image/png..." << std::endl;

        // Download the file
        bool success = simple_http_client::SimpleHttpClient::Download(
            "https://httpbin.org/image/png",
            save_path);

        if (success) {
            // Check file size
            std::uintmax_t file_size = std::filesystem::file_size(save_path);
            std::cout << "  ✓ File downloaded successfully!" << std::endl;
            std::cout << "  ✓ Saved to: " << save_path << std::endl;
            std::cout << "  ✓ File size: " << file_size << " bytes" << std::endl;

            // Clean up
            std::filesystem::remove(save_path);
            std::cout << "  ✓ Cleaned up test file" << std::endl;

            return 0;
        } else {
            std::cerr << "  ✗ Download failed" << std::endl;
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "  ✗ Error: " << e.what() << std::endl;
        return 1;
    }
}

} // namespace examples
