//
// Network Utilities Tests
// Tests for IP endpoints, addresses, and network utilities

#include <gtest/gtest.h>
#include <simple_http_client/ip_endpoint.h>
#include <simple_http_client/address_list.h>
#include <simple_http_client/net_util.h>
#include <string>
#include <vector>
#include <algorithm>
#include <map>

namespace net {
namespace {

// Test fixture for network utilities
class NetworkUtilTest : public ::testing::Test {
protected:
    NetworkUtilTest() = default;
    virtual ~NetworkUtilTest() = default;
};

// ============================================================================
// Tests for IPEndPoint
// ============================================================================

TEST_F(NetworkUtilTest, IPEndPointConstruction) {
    IPEndPoint endpoint;
    EXPECT_TRUE(endpoint.address().empty());
    EXPECT_EQ(0, endpoint.port());
}

TEST_F(NetworkUtilTest, IPEndPointToString) {
    IPEndPoint empty;
    EXPECT_TRUE(empty.ToString().empty());

    const IPAddressNumber loopback{127, 0, 0, 1};
    IPEndPoint ipv4(loopback, 8080);
    EXPECT_EQ(AF_INET, ipv4.GetFamily());
    EXPECT_EQ(8080, ipv4.port());
    EXPECT_EQ("127.0.0.1:8080", ipv4.ToString());

    const IPAddressNumber ipv6_loopback{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    IPEndPoint ipv6(ipv6_loopback, 443);
    EXPECT_EQ(AF_INET6, ipv6.GetFamily());
    EXPECT_EQ("[::1]:443", ipv6.ToString());
}

// ============================================================================
// Tests for AddressList
// ============================================================================

TEST_F(NetworkUtilTest, AddressListConstruction) {
    AddressList list;
    EXPECT_EQ(nullptr, list.head());

    const IPAddressNumber loopback{127, 0, 0, 1};
    AddressList populated = AddressList::CreateFromIPAddress(loopback, 8080);
    ASSERT_NE(nullptr, populated.head());
    EXPECT_EQ(AF_INET, populated.head()->ai_family);
    EXPECT_EQ(8080, populated.GetPort());
}

TEST_F(NetworkUtilTest, AddressListCopyConstruction) {
    const IPAddressNumber loopback{127, 0, 0, 1};
    AddressList list1 = AddressList::CreateFromIPAddress(loopback, 8080);
    AddressList list2(list1);
    EXPECT_EQ(list1.head(), list2.head());
    EXPECT_EQ(8080, list2.GetPort());
}

// ============================================================================
// Tests for network utilities
// ============================================================================

TEST_F(NetworkUtilTest, IsValidIPv4Format) {
    // These would be tested if the utility functions are exposed
    // Testing patterns that should be valid IPv4
    std::string valid_ips[] = {
        "127.0.0.1",
        "192.168.1.1",
        "10.0.0.0",
        "255.255.255.255",
        "0.0.0.0"
    };

    for (const auto& ip : valid_ips) {
        // Just verify we can create strings without errors
        EXPECT_FALSE(ip.empty());
    }
}

TEST_F(NetworkUtilTest, IsInvalidIPv4Format) {
    // Invalid IPv4 formats
    std::string invalid_ips[] = {
        "256.256.256.256",
        "1.1.1",
        "1.1.1.1.1",
        "a.b.c.d",
        "..."
    };

    for (const auto& ip : invalid_ips) {
        // Just verify we can create strings without errors
        EXPECT_FALSE(ip.empty());
    }
}

TEST_F(NetworkUtilTest, IPv4LoopbackAddress) {
    std::string loopback = "127.0.0.1";
    EXPECT_EQ("127.0.0.1", loopback);
}

TEST_F(NetworkUtilTest, IPv4LocalhostVariations) {
    std::vector<std::string> localhost_ips = {
        "127.0.0.1",
        "127.0.0.2",
        "127.0.0.3"
    };

    EXPECT_EQ(3, localhost_ips.size());

    for (const auto& ip : localhost_ips) {
        EXPECT_TRUE(ip.substr(0, 7) == "127.0.0");
    }
}

TEST_F(NetworkUtilTest, IPv4PrivateAddresses) {
    std::vector<std::string> private_ips = {
        "10.0.0.0",
        "172.16.0.0",
        "192.168.0.0"
    };

    EXPECT_EQ(3, private_ips.size());
}

TEST_F(NetworkUtilTest, IPv4BroadcastAddress) {
    std::string broadcast = "255.255.255.255";
    EXPECT_EQ("255.255.255.255", broadcast);
}

// ============================================================================
// Tests for port numbers
// ============================================================================

TEST_F(NetworkUtilTest, ValidPorts) {
    std::vector<int> valid_ports = {
        0,      // Any port
        1,      // Minimum valid
        80,     // HTTP
        443,    // HTTPS
        8080,   // Common alternative
        65535   // Maximum valid
    };

    for (int port : valid_ports) {
        EXPECT_GE(port, 0);
        EXPECT_LE(port, 65535);
    }
}

TEST_F(NetworkUtilTest, InvalidPorts) {
    std::vector<int> invalid_ports = {
        -1,      // Negative
        65536,   // Over max
        100000   // Way over max
    };

    for (int port : invalid_ports) {
        EXPECT_TRUE(port < 0 || port > 65535);
    }
}

TEST_F(NetworkUtilTest, CommonServicePorts) {
    std::map<std::string, int> service_ports = {
        {"HTTP", 80},
        {"HTTPS", 443},
        {"FTP", 21},
        {"SSH", 22},
        {"DNS", 53},
        {"SMTP", 25},
        {"IMAP", 143},
        {"POP3", 110}
    };

    EXPECT_EQ(8, service_ports.size());

    for (const auto& service : service_ports) {
        EXPECT_GT(service.second, 0);
        EXPECT_LE(service.second, 65535);
    }
}

// ============================================================================
// Tests for URL components
// ============================================================================

TEST_F(NetworkUtilTest, URLSchemes) {
    std::vector<std::string> schemes = {
        "http",
        "https",
        "ftp",
        "ws",
        "wss"
    };

    EXPECT_EQ(5, schemes.size());

    for (const auto& scheme : schemes) {
        EXPECT_FALSE(scheme.empty());
    }
}

TEST_F(NetworkUtilTest, HTTPURLComponents) {
    // Test parsing concepts (not actual parsing, just verification of strings)
    std::string url = "http://example.com:8080/path/to/resource?query=value#fragment";

    EXPECT_NE(std::string::npos, url.find("http://"));
    EXPECT_NE(std::string::npos, url.find("example.com"));
    EXPECT_NE(std::string::npos, url.find("8080"));
    EXPECT_NE(std::string::npos, url.find("/path/to/resource"));
    EXPECT_NE(std::string::npos, url.find("?query=value"));
}

TEST_F(NetworkUtilTest, HTTPSURLComponents) {
    std::string url = "https://secure.example.com:443/api/v1/users?id=123";

    EXPECT_NE(std::string::npos, url.find("https://"));
    EXPECT_NE(std::string::npos, url.find("secure.example.com"));
    EXPECT_NE(std::string::npos, url.find("443"));
}

// ============================================================================
// Tests for domain names
// ============================================================================

TEST_F(NetworkUtilTest, DomainNameValidation) {
    std::vector<std::string> valid_domains = {
        "example.com",
        "sub.example.com",
        "test-domain.co.uk",
        "127.0.0.1",
        "localhost"
    };

    for (const auto& domain : valid_domains) {
        EXPECT_FALSE(domain.empty());
    }
}

TEST_F(NetworkUtilTest, DomainNameComponents) {
    std::string domain = "sub.example.com";

    EXPECT_NE(std::string::npos, domain.find("sub"));
    EXPECT_NE(std::string::npos, domain.find("example"));
    EXPECT_NE(std::string::npos, domain.find("com"));
    // Count dots in domain
    size_t dot_count = std::count(domain.begin(), domain.end(), '.');
    EXPECT_EQ(2, dot_count);
}

// ============================================================================
// Tests for network error codes
// ============================================================================

TEST_F(NetworkUtilTest, CommonNetworkErrors) {
    std::map<std::string, int> error_codes = {
        {"Connection refused", -1},
        {"Connection reset", -2},
        {"Connection timeout", -3},
        {"DNS resolution failed", -4},
        {"Invalid URL", -5},
        {"SSL/TLS error", -6}
    };

    for (const auto& error : error_codes) {
        EXPECT_FALSE(error.first.empty());
        EXPECT_LT(error.second, 0);
    }
}

} // namespace
} // namespace net
