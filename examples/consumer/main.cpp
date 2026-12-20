#include <libnetclient.h>
#include <simple_http_client/logger.h>
#include <simple_http_client/proxy.h>
#include <simple_http_client/simple_http_client.h>

#include <iostream>

int main(int argc, char** argv) {
    using simple_http_client::SimpleHttpClient;

    if (argc == 1) {
        // No network access is needed for this smoke-test mode. Linking this
        // executable still verifies the library and its transitive dependencies.
        std::cout << "simplehttpclient consumer OK; timeout="
                  << SimpleHttpClient::GetTimeout() << "ms\n";
        return 0;
    }

    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " [url]\n";
        return 2;
    }

    const auto response = SimpleHttpClient::GetDetailed(argv[1]);
    if (response.HasError()) {
        std::cerr << "Request failed: " << response.GetError() << '\n';
        return 1;
    }

    std::cout << "HTTP " << response.GetStatusCode() << '\n'
              << response.GetBody() << '\n';
    return response.IsSuccessful() ? 0 : 1;
}
