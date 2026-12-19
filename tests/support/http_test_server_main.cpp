// Standalone loopback server for manual testing and examples.
//
//   http_test_server [--https] [port]
//
// Press Enter to stop the server.

#include "test_http_server.h"

#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    int port = 0;
    bool use_tls = false;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--https") {
            use_tls = true;
            continue;
        }
        try {
            port = std::stoi(argument);
        } catch (...) {
            std::cerr << "Invalid argument: " << argument << "\n";
            return 1;
        }
    }

    test_support::TestHttpServer server;
    test_support::InstallDefaultRoutes(server);
    const bool started = use_tls ? server.StartHttps(port) : server.Start(port);
    if (!started) {
        std::cerr << "Failed to start HTTP test server on port " << port << "\n";
        return 1;
    }

    if (use_tls) {
        const char* ca_path = "http_test_server_ca.pem";
        std::ofstream ca_file(ca_path, std::ios::binary | std::ios::trunc);
        ca_file << server.certificate_pem();
        ca_file.close();
        std::cout << "Test CA written to " << ca_path << "\n"
                  << "Trust it with SimpleHttpClient::SetCaBundleFile() or "
                  << "curl --cacert " << ca_path << "\n";
    }

    std::cout << (use_tls ? "HTTPS" : "HTTP")
              << " test server listening at " << server.base_url() << "\n";
    std::cout << "Routes: /ok /echo-header /post /slow /redirect /status /close\n";
    std::cout << "Press Enter to stop...\n" << std::flush;

    std::string line;
    std::getline(std::cin, line);

    server.Stop();
    return 0;
}
