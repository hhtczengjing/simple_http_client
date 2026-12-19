#include <gtest/gtest.h>
#include <simple_http_client/address_list.h>

#include <cstring>
#include <string>

#ifndef _WIN32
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

IPAddressNumber IPv4(unsigned char a, unsigned char b,
                     unsigned char c, unsigned char d) {
    return IPAddressNumber{a, b, c, d};
}

IPAddressNumber IPv6Loopback() {
    return IPAddressNumber{0, 0, 0, 0, 0, 0, 0, 0,
                           0, 0, 0, 0, 0, 0, 0, 1};
}

int CountAddresses(const addrinfo* head) {
    int count = 0;
    for (const auto* current = head; current != nullptr;
         current = current->ai_next) {
        ++count;
    }
    return count;
}

class AddressListTest : public ::testing::Test {
protected:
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

TEST_F(AddressListTest, DefaultListHasNoHeadAndNoCanonicalName) {
    AddressList list;
    EXPECT_EQ(nullptr, list.head());
    std::string name = "unchanged";
    EXPECT_FALSE(list.GetCanonicalName(&name));
    EXPECT_EQ("unchanged", name);
}

TEST_F(AddressListTest, CreatesIPv4AndIPv6AddressesWithPorts) {
    auto ipv4 = AddressList::CreateFromIPAddress(IPv4(127, 0, 0, 1), 8080);
    std::string canonical = "unchanged";
    EXPECT_FALSE(ipv4.GetCanonicalName(&canonical));
    EXPECT_EQ("unchanged", canonical);
    ASSERT_NE(nullptr, ipv4.head());
    EXPECT_EQ(AF_INET, ipv4.head()->ai_family);
    EXPECT_EQ(SOCK_STREAM, ipv4.head()->ai_socktype);
    EXPECT_EQ(8080, ipv4.GetPort());
    EXPECT_EQ(nullptr, ipv4.head()->ai_next);

    auto ipv6 = AddressList::CreateFromIPAddress(IPv6Loopback(), 443);
    ASSERT_NE(nullptr, ipv6.head());
    EXPECT_EQ(AF_INET6, ipv6.head()->ai_family);
    EXPECT_EQ(443, ipv6.GetPort());
}

TEST_F(AddressListTest, CanonicalizesSingleAddress) {
    auto list = AddressList::CreateFromIPAddressWithCname(
        IPv4(127, 0, 0, 1), 80, true);
    std::string name;
    ASSERT_TRUE(list.GetCanonicalName(&name));
    EXPECT_EQ("127.0.0.1", name);
}

TEST_F(AddressListTest, CreatesListsAndStoresCanonicalNameOnFirstEntry) {
    const IPAddressList addresses{
        IPv4(127, 0, 0, 1),
        IPv6Loopback(),
        IPv4(192, 168, 1, 20),
    };
    auto list = AddressList::CreateFromIPAddressList(addresses, "example.test");
    ASSERT_NE(nullptr, list.head());
    EXPECT_EQ(3, CountAddresses(list.head()));
    ASSERT_NE(nullptr, list.head()->ai_canonname);
    EXPECT_EQ("example.test", std::string(list.head()->ai_canonname));
    EXPECT_EQ(AF_INET6, list.head()->ai_next->ai_family);
    EXPECT_EQ(nullptr, list.head()->ai_next->ai_canonname);
}

TEST_F(AddressListTest, CopyAndAssignmentShareDataUntilPortChanges) {
    auto original = AddressList::CreateFromIPAddress(IPv4(127, 0, 0, 1), 80);
    AddressList copy(original);
    AddressList assigned;
    assigned = original;

    EXPECT_EQ(original.head(), copy.head());
    EXPECT_EQ(original.head(), assigned.head());

    copy.SetPort(8080);
    EXPECT_EQ(80, original.GetPort());
    EXPECT_EQ(8080, copy.GetPort());
    EXPECT_NE(original.head(), copy.head());
}

TEST_F(AddressListTest, CopiesWholeAndFirstAddressChains) {
    const IPAddressList addresses{IPv4(127, 0, 0, 1), IPv4(10, 0, 0, 2)};
    auto list = AddressList::CreateFromIPAddressList(addresses, "chain");

    auto whole = AddressList::CreateByCopying(list.head());
    ASSERT_NE(nullptr, whole.head());
    EXPECT_EQ(2, CountAddresses(whole.head()));
    EXPECT_NE(list.head(), whole.head());
    EXPECT_NE(list.head()->ai_next, whole.head()->ai_next);
    ASSERT_NE(nullptr, whole.head()->ai_canonname);
    EXPECT_STREQ("chain", whole.head()->ai_canonname);

    auto first = AddressList::CreateByCopyingFirstAddress(list.head());
    ASSERT_NE(nullptr, first.head());
    EXPECT_EQ(1, CountAddresses(first.head()));
    EXPECT_EQ(nullptr, first.head()->ai_next);
}

TEST_F(AddressListTest, CreatesFromSockaddrIPv4AndIPv6) {
    sockaddr_in ipv4 = {};
    ipv4.sin_family = AF_INET;
    ipv4.sin_port = htons(9000);
    ASSERT_EQ(1, ParseIpAddress(AF_INET, "127.0.0.1", &ipv4.sin_addr));

    auto list4 = AddressList::CreateFromSockaddr(
        reinterpret_cast<const sockaddr*>(&ipv4), sizeof(ipv4),
        SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(nullptr, list4.head());
    EXPECT_EQ(AF_INET, list4.head()->ai_family);
    EXPECT_EQ(sizeof(sockaddr_in), list4.head()->ai_addrlen);
    EXPECT_EQ(9000, list4.GetPort());

    sockaddr_in6 ipv6 = {};
    ipv6.sin6_family = AF_INET6;
    ipv6.sin6_port = htons(9001);
    ASSERT_EQ(1, ParseIpAddress(AF_INET6, "::1", &ipv6.sin6_addr));

    auto list6 = AddressList::CreateFromSockaddr(
        reinterpret_cast<const sockaddr*>(&ipv6), sizeof(ipv6),
        SOCK_DGRAM, IPPROTO_UDP);
    ASSERT_NE(nullptr, list6.head());
    EXPECT_EQ(AF_INET6, list6.head()->ai_family);
    EXPECT_EQ(SOCK_DGRAM, list6.head()->ai_socktype);
    EXPECT_EQ(IPPROTO_UDP, list6.head()->ai_protocol);
    EXPECT_EQ(9001, list6.GetPort());
}

TEST_F(AddressListTest, AppendsCopiedChainAndStripsAppendedCanonicalNames) {
    auto original = AddressList::CreateFromIPAddress(IPv4(127, 0, 0, 1), 80);
    AddressList untouched(original);
    const auto* original_head = original.head();

    const IPAddressList addresses{IPv4(10, 0, 0, 2), IPv4(10, 0, 0, 3)};
    auto appended = AddressList::CreateFromIPAddressList(addresses, "append");

    original.Append(appended.head());
    EXPECT_EQ(3, CountAddresses(original.head()));
    EXPECT_NE(original_head, original.head());
    EXPECT_EQ(original_head, untouched.head());
    EXPECT_EQ(1, CountAddresses(untouched.head()));
    EXPECT_EQ(nullptr, original.head()->ai_next->ai_canonname);
    EXPECT_EQ(nullptr, original.head()->ai_next->ai_next->ai_canonname);
}

TEST_F(AddressListTest, CreateAddressListUsingPortHandlesSameAndDifferentPorts) {
    auto list = AddressList::CreateFromIPAddress(IPv4(127, 0, 0, 1), 80);
    const auto* same_head = list.head();

    auto same = CreateAddressListUsingPort(list, 80);
    EXPECT_EQ(same_head, same.head());

    auto changed = CreateAddressListUsingPort(list, 81);
    EXPECT_EQ(80, list.GetPort());
    EXPECT_EQ(81, changed.GetPort());
    EXPECT_NE(list.head(), changed.head());
}

TEST_F(AddressListTest, AdoptsSystemAddrinfo) {
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* result = nullptr;
    ASSERT_EQ(0, getaddrinfo("127.0.0.1", "8080", &hints, &result));
    ASSERT_NE(nullptr, result);

    AddressList adopted = AddressList::CreateByAdoptingFromSystem(result);
    ASSERT_NE(nullptr, adopted.head());
    EXPECT_EQ(AF_INET, adopted.head()->ai_family);
    EXPECT_EQ(8080, adopted.GetPort());
}

}  // namespace
}  // namespace net
