/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */
#include <gtest/gtest.h>
#include <string>
#include "http/HeaderUtility.h"

namespace TUS::Test::Http {
    using TUS::Http::HeaderUtility;

    TEST(HeaderUtilityTest, Base64EncodeRfc4648Vectors) {
        EXPECT_EQ(HeaderUtility::base64Encode(""), "");
        EXPECT_EQ(HeaderUtility::base64Encode("f"), "Zg==");
        EXPECT_EQ(HeaderUtility::base64Encode("fo"), "Zm8=");
        EXPECT_EQ(HeaderUtility::base64Encode("foo"), "Zm9v");
        EXPECT_EQ(HeaderUtility::base64Encode("foob"), "Zm9vYg==");
        EXPECT_EQ(HeaderUtility::base64Encode("fooba"), "Zm9vYmE=");
        EXPECT_EQ(HeaderUtility::base64Encode("foobar"), "Zm9vYmFy");
    }

    TEST(HeaderUtilityTest, Base64EncodeBinaryAndHeaderBreakingInput) {
        EXPECT_EQ(HeaderUtility::base64Encode(std::string("\xff\xfe\x00", 3)), "//4A");
        const std::string encoded = HeaderUtility::base64Encode("evil\r\nX-Injected: 1.txt");
        EXPECT_TRUE(HeaderUtility::isValidHeaderValue(encoded));
        EXPECT_EQ(encoded.find_first_of("\r\n "), std::string::npos);
    }

    TEST(HeaderUtilityTest, HeaderNameValidation) {
        EXPECT_TRUE(HeaderUtility::isValidHeaderName("Upload-Offset"));
        EXPECT_TRUE(HeaderUtility::isValidHeaderName("X-Custom_Header.1"));
        EXPECT_FALSE(HeaderUtility::isValidHeaderName(""));
        EXPECT_FALSE(HeaderUtility::isValidHeaderName("Bad Name"));
        EXPECT_FALSE(HeaderUtility::isValidHeaderName("Bad:Name"));
        EXPECT_FALSE(HeaderUtility::isValidHeaderName("Bad\r\nName"));
    }

    TEST(HeaderUtilityTest, HeaderValueValidation) {
        EXPECT_TRUE(HeaderUtility::isValidHeaderValue(""));
        EXPECT_TRUE(HeaderUtility::isValidHeaderValue("filename dGVzdC50eHQ="));
        EXPECT_TRUE(HeaderUtility::isValidHeaderValue("a\tb"));
        EXPECT_FALSE(HeaderUtility::isValidHeaderValue("a\rb"));
        EXPECT_FALSE(HeaderUtility::isValidHeaderValue("a\nb"));
        EXPECT_FALSE(HeaderUtility::isValidHeaderValue(std::string("a\0b", 3)));
        EXPECT_FALSE(HeaderUtility::isValidHeaderValue("a\x7f"));
    }

    TEST(HeaderUtilityTest, UrlValidation) {
        EXPECT_TRUE(HeaderUtility::isAllowedUrl("http://localhost:8080/files/"));
        EXPECT_TRUE(HeaderUtility::isAllowedUrl("HTTPS://example.com/files/"));
        EXPECT_FALSE(HeaderUtility::isAllowedUrl(""));
        EXPECT_FALSE(HeaderUtility::isAllowedUrl("file:///etc/passwd"));
        EXPECT_FALSE(HeaderUtility::isAllowedUrl("ftp://example.com/"));
        EXPECT_FALSE(HeaderUtility::isAllowedUrl("gopher://example.com/"));
        EXPECT_FALSE(HeaderUtility::isAllowedUrl("example.com/files"));
        EXPECT_FALSE(HeaderUtility::isAllowedUrl("http://example.com/\r\nX: 1"));
        EXPECT_FALSE(HeaderUtility::isAllowedUrl("http://example.com/a b"));
        EXPECT_TRUE(HeaderUtility::isPlainHttpUrl("Http://example.com"));
        EXPECT_FALSE(HeaderUtility::isPlainHttpUrl("https://example.com"));
    }
} // namespace TUS::Test::Http
