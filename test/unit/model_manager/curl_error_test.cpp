#include "flock/model_manager/providers/handlers/curl_util.hpp"
#include <curl/curl.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace flock {

namespace {

size_t CountOccurrences(const std::string& haystack, const std::string& needle) {
    size_t count = 0;
    size_t position = haystack.find(needle);
    while (position != std::string::npos) {
        ++count;
        position = haystack.find(needle, position + needle.size());
    }
    return count;
}

}// namespace

TEST(CurlErrorTest, SilentWhenTheTransferSucceeded) {
    EXPECT_EQ(DescribeCurlError(CURLE_OK, "stale buffer content"), "");
}

TEST(CurlErrorTest, NamesTheCodeForAConnectionFailure) {
    const std::string message = DescribeCurlError(CURLE_COULDNT_CONNECT, "Failed to connect to 127.0.0.1 port 1");
    EXPECT_THAT(message, testing::HasSubstr("curl 7"));
    EXPECT_THAT(message, testing::HasSubstr("Failed to connect to 127.0.0.1 port 1"));
    EXPECT_THAT(message, testing::HasSubstr("not reachable"));
}

TEST(CurlErrorTest, PointsTrustFailuresAtTheCabundleOverride) {
    const std::string message = DescribeCurlError(CURLE_SSL_CACERT, "");
    EXPECT_THAT(message, testing::HasSubstr("curl 60"));
    EXPECT_THAT(message, testing::HasSubstr("FLOCK_CA_BUNDLE"));
}

TEST(CurlErrorTest, PointsAMissingCabundleFileAtTheOverride) {
    const std::string buffer = "error setting certificate file: /etc/pki/tls/certs/ca-bundle.crt";
    const std::string message = DescribeCurlError(CURLE_SSL_CACERT_BADFILE, buffer.c_str());
    EXPECT_THAT(message, testing::HasSubstr("curl 77"));
    EXPECT_THAT(message, testing::HasSubstr(buffer));
    EXPECT_THAT(message, testing::HasSubstr("FLOCK_CA_BUNDLE"));
}

TEST(CurlErrorTest, KeepsTheVerboseBufferWhenItAddsSomething) {
    const std::string buffer = "server certificate verification failed. CAfile: none";
    const std::string message = DescribeCurlError(CURLE_SSL_CONNECT_ERROR, buffer.c_str());
    EXPECT_THAT(message, testing::HasSubstr(buffer));
}

TEST(CurlErrorTest, DoesNotRepeatCurlsOwnMessage) {
    const std::string curl_message = curl_easy_strerror(CURLE_COULDNT_CONNECT);
    const std::string message = DescribeCurlError(CURLE_COULDNT_CONNECT, curl_message.c_str());
    EXPECT_EQ(CountOccurrences(message, curl_message), 1U);
}

TEST(CurlErrorTest, DropsTrailingNewlinesFromTheBuffer) {
    const std::string buffer = "Could not resolve host: no.such.host.invalid\n";
    const std::string message = DescribeCurlError(CURLE_COULDNT_RESOLVE_HOST, buffer.c_str());
    EXPECT_THAT(message, testing::HasSubstr("Could not resolve host: no.such.host.invalid -"));
}

}// namespace flock
