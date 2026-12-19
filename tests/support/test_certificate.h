#ifndef SIMPLE_HTTP_CLIENT_TEST_SUPPORT_TEST_CERTIFICATE_H_
#define SIMPLE_HTTP_CLIENT_TEST_SUPPORT_TEST_CERTIFICATE_H_

#include <string>

namespace test_support {

struct TestCertificate {
    std::string certificate_pem;
    std::string private_key_pem;

    bool valid() const {
        return !certificate_pem.empty() && !private_key_pem.empty();
    }
};

// Generates a test-only CA/server certificate valid for ten years with:
//   CN=Simple HTTP Client Test CA
//   SAN=DNS:localhost,IP:127.0.0.1
// The key is only used by the in-process test server.
TestCertificate GenerateTestCertificate();

} // namespace test_support

#endif // SIMPLE_HTTP_CLIENT_TEST_SUPPORT_TEST_CERTIFICATE_H_
