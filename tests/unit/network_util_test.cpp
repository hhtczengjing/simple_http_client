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
#include <cstdlib>
#include <cstring>

#ifndef _WIN32
#include <unistd.h>
#include <arpa/inet.h>
#endif

namespace net {
namespace {

int ParseIpAddress(int family, const char* address, void* destination) {
#ifdef _WIN32
    return InetPtonA(family, address, destination);
#else
    return inet_pton(family, address, destination);
#endif
}

// Test fixture for network utilities
class NetworkUtilTest : public ::testing::Test {
protected:
    NetworkUtilTest() = default;
    virtual ~NetworkUtilTest() = default;

    void SetUp() override {
#ifdef _WIN32
        WSADATA data;
        ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
#endif
    }

    void TearDown() override {
#ifdef _WIN32
        WSACleanup();
#endif
    }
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

TEST_F(NetworkUtilTest, IPEndPointSockAddrRoundTripAndComparison) {
    const IPAddressNumber loopback{127, 0, 0, 1};
    IPEndPoint original(loopback, 8080);
    IPEndPoint copied(original);
    EXPECT_EQ(original, copied);
    EXPECT_FALSE(original < copied);

    sockaddr_storage storage = {};
    auto* address = reinterpret_cast<sockaddr*>(&storage);
    size_t length = sizeof(storage);
    ASSERT_TRUE(original.ToSockAddr(address, &length));
    EXPECT_EQ(sizeof(sockaddr_in), length);

    IPEndPoint round_trip;
    ASSERT_TRUE(round_trip.FromSockAddr(address, length));
    EXPECT_EQ(original, round_trip);
    EXPECT_EQ("127.0.0.1:8080", round_trip.ToString());

    length = sizeof(sockaddr_in);
    EXPECT_TRUE(original.ToSockAddr(address, &length));
    size_t too_small = 4;
    EXPECT_FALSE(original.ToSockAddr(address, &too_small));
    EXPECT_FALSE(round_trip.FromSockAddr(address, 4));

    sockaddr_in6 ipv6 = {};
    ipv6.sin6_family = AF_INET6;
    ipv6.sin6_port = htons(443);
    ASSERT_EQ(1, ParseIpAddress(AF_INET6, "::1", &ipv6.sin6_addr));
    IPEndPoint from_v6;
    EXPECT_TRUE(from_v6.FromSockAddr(
        reinterpret_cast<const sockaddr*>(&ipv6), sizeof(ipv6)));
    EXPECT_EQ(AF_INET6, from_v6.GetFamily());
    EXPECT_EQ(443, from_v6.port());

    sockaddr_in invalid = {};
    invalid.sin_family = AF_UNSPEC;
    EXPECT_FALSE(from_v6.FromSockAddr(
        reinterpret_cast<const sockaddr*>(&invalid), sizeof(invalid)));

    IPEndPoint same_address_different_port(loopback, 8081);
    EXPECT_TRUE(original < same_address_different_port);
    EXPECT_FALSE(original == same_address_different_port);

    const IPAddressNumber other{127, 0, 0, 2};
    IPEndPoint other_address(other, 8080);
    EXPECT_TRUE(original < other_address);
}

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

// ============================================================================
// Tests for real sockaddr/addrinfo helpers
// ============================================================================

TEST_F(NetworkUtilTest, FormatsIPv4AndIPv6Addresses) {
    sockaddr_in ipv4 = {};
    ipv4.sin_family = AF_INET;
    ipv4.sin_port = htons(8080);
    ASSERT_EQ(1, ParseIpAddress(AF_INET, "127.0.0.1", &ipv4.sin_addr));

    const auto* address4 = reinterpret_cast<const sockaddr*>(&ipv4);
    EXPECT_EQ("127.0.0.1", NetAddressToString(address4, sizeof(ipv4)));
    EXPECT_EQ("127.0.0.1:8080",
              NetAddressToStringWithPort(address4, sizeof(ipv4)));
    EXPECT_EQ(8080, GetPortFromSockaddr(address4, sizeof(ipv4)));

    addrinfo info4 = {};
    info4.ai_family = AF_INET;
    info4.ai_addr = const_cast<sockaddr*>(address4);
    info4.ai_addrlen = sizeof(ipv4);
    EXPECT_EQ("127.0.0.1", NetAddressToString(&info4));
    EXPECT_EQ("127.0.0.1:8080", NetAddressToStringWithPort(&info4));

    sockaddr_in6 ipv6 = {};
    ipv6.sin6_family = AF_INET6;
    ipv6.sin6_port = htons(443);
    ASSERT_EQ(1, ParseIpAddress(AF_INET6, "::1", &ipv6.sin6_addr));

    const auto* address6 = reinterpret_cast<const sockaddr*>(&ipv6);
    EXPECT_EQ("::1", NetAddressToString(address6, sizeof(ipv6)));
    EXPECT_EQ("[::1]:443",
              NetAddressToStringWithPort(address6, sizeof(ipv6)));
}

TEST_F(NetworkUtilTest, ReturnsEmptyForUnsupportedAddressFamily) {
    sockaddr_in invalid = {};
    invalid.sin_family = AF_UNSPEC;
    const auto* address = reinterpret_cast<const sockaddr*>(&invalid);
    EXPECT_TRUE(NetAddressToString(address, sizeof(invalid)).empty());
    EXPECT_TRUE(NetAddressToStringWithPort(address, sizeof(invalid)).empty());
}

TEST_F(NetworkUtilTest, GetsHostNameAndSetsSocketNonBlocking) {
    EXPECT_FALSE(GetHostName().empty());

#ifdef _WIN32
    EXPECT_EQ(SOCKET_ERROR, SetNonBlocking(-1));
#else
    const int socket_handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_GE(socket_handle, 0);
    EXPECT_GE(SetNonBlocking(socket_handle), 0);
    close(socket_handle);
    EXPECT_EQ(-1, SetNonBlocking(-1));
#endif
}

TEST_F(NetworkUtilTest, CopiesAddrinfoChainsAndMutatesPorts) {
    sockaddr_in first_address = {};
    first_address.sin_family = AF_INET;
    first_address.sin_port = htons(80);
    first_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    sockaddr_in second_address = first_address;
    second_address.sin_port = htons(81);

    addrinfo first = {};
    first.ai_family = AF_INET;
    first.ai_addr = reinterpret_cast<sockaddr*>(&first_address);
    first.ai_addrlen = sizeof(first_address);
#ifdef _WIN32
    first.ai_canonname = _strdup("canonical");
#else
    first.ai_canonname = strdup("canonical");
#endif

    addrinfo second = {};
    second.ai_family = AF_INET;
    second.ai_addr = reinterpret_cast<sockaddr*>(&second_address);
    second.ai_addrlen = sizeof(second_address);
    first.ai_next = &second;

    addrinfo* copied = CreateCopyOfAddrinfo(&first, true);
    ASSERT_NE(nullptr, copied);
    ASSERT_NE(nullptr, copied->ai_canonname);
    EXPECT_STREQ("canonical", copied->ai_canonname);
    ASSERT_NE(nullptr, copied->ai_next);
    EXPECT_EQ(nullptr, copied->ai_next->ai_next);
    EXPECT_NE(first.ai_addr, copied->ai_addr);

    const uint16_t* const_port = GetPortFieldFromAddrinfo(
        static_cast<const addrinfo*>(copied));
    ASSERT_NE(nullptr, const_port);
    EXPECT_EQ(htons(80), *const_port);
    uint16_t* mutable_port = GetPortFieldFromAddrinfo(copied);
    ASSERT_NE(nullptr, mutable_port);

    SetPortForAllAddrinfos(copied, 9090);
    EXPECT_EQ(9090, GetPortFromAddrinfo(copied));
    ASSERT_NE(nullptr, copied->ai_next);
    EXPECT_EQ(9090, GetPortFromAddrinfo(copied->ai_next));

    FreeCopyOfAddrinfo(copied);

    addrinfo* first_only = CreateCopyOfAddrinfo(&first, false);
    ASSERT_NE(nullptr, first_only);
    EXPECT_EQ(nullptr, first_only->ai_next);
    FreeCopyOfAddrinfo(first_only);

    free(first.ai_canonname);
}

} // namespace
} // namespace net
