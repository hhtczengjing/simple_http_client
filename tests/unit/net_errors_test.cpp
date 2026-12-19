#include <gtest/gtest.h>
#include <simple_http_client/net_errors.h>

#include <string>

namespace net {
namespace {

TEST(NetErrorsTest, FormatsEveryGeneratedErrorCode) {
#define NET_ERROR(label, value)                                               \
    EXPECT_STREQ("net::ERR_" #label, ErrorToString(ERR_##label));
#include "simple_http_client/net_error_list.h"
#undef NET_ERROR
}

TEST(NetErrorsTest, FormatsOkAndUnknownErrors) {
    EXPECT_STREQ("net::OK", ErrorToString(0));
    EXPECT_STREQ("net::<unknown>", ErrorToString(1));
    EXPECT_STREQ("net::<unknown>", ErrorToString(-999999));
}

TEST(NetErrorsTest, DetectsCertificateErrorRange) {
    EXPECT_TRUE(IsCertificateError(ERR_CERT_BEGIN));
    EXPECT_TRUE(IsCertificateError(ERR_CERT_COMMON_NAME_INVALID));
    EXPECT_FALSE(IsCertificateError(ERR_CERT_END));
    EXPECT_FALSE(IsCertificateError(ERR_FAILED));
    EXPECT_FALSE(IsCertificateError(OK));
}

}  // namespace
}  // namespace net
