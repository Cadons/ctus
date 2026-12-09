/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include "http/HeaderUtility.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

using TUS::Http::HeaderUtility;

namespace {
    bool startsWithIgnoreCase(std::string_view text, std::string_view prefix) {
        if (text.size() < prefix.size()) {
            return false;
        }
        return std::equal(prefix.begin(), prefix.end(), text.begin(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    }

    bool isControlCharacter(unsigned char c) {
        return c < 0x20 || c == 0x7F;
    }
} // namespace

bool HeaderUtility::isValidHeaderName(std::string_view name) {
    if (name.empty()) {
        return false;
    }
    // RFC 9110 section 5.6.2: token = 1*tchar
    constexpr std::string_view tcharSymbols = "!#$%&'*+-.^_`|~";
    return std::ranges::all_of(name, [&tcharSymbols](char ch) {
        const auto c = static_cast<unsigned char>(ch);
        return std::isalnum(c) != 0 || tcharSymbols.find(ch) != std::string_view::npos;
    });
}

bool HeaderUtility::isValidHeaderValue(std::string_view value) {
    return std::ranges::none_of(value, [](char ch) {
        const auto c = static_cast<unsigned char>(ch);
        return c != '\t' && isControlCharacter(c);
    });
}

bool HeaderUtility::isAllowedUrl(std::string_view url) {
    if (!startsWithIgnoreCase(url, "http://") && !startsWithIgnoreCase(url, "https://")) {
        return false;
    }
    return std::ranges::none_of(url, [](char ch) {
        const auto c = static_cast<unsigned char>(ch);
        return c == ' ' || isControlCharacter(c);
    });
}

bool HeaderUtility::isPlainHttpUrl(std::string_view url) {
    return startsWithIgnoreCase(url, "http://");
}

std::string HeaderUtility::base64Encode(std::string_view data) {
    constexpr std::array<char, 64> alphabet = {
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
        'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', 'a', 'b', 'c', 'd', 'e', 'f',
        'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v',
        'w', 'x', 'y', 'z', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '/'
    };

    std::string encoded;
    encoded.reserve(((data.size() + 2) / 3) * 4);

    size_t i = 0;
    for (; i + 2 < data.size(); i += 3) {
        const auto triple = (static_cast<unsigned char>(data[i]) << 16) |
                            (static_cast<unsigned char>(data[i + 1]) << 8) |
                            static_cast<unsigned char>(data[i + 2]);
        encoded.push_back(alphabet[(triple >> 18) & 0x3F]);
        encoded.push_back(alphabet[(triple >> 12) & 0x3F]);
        encoded.push_back(alphabet[(triple >> 6) & 0x3F]);
        encoded.push_back(alphabet[triple & 0x3F]);
    }

    if (const size_t remaining = data.size() - i; remaining == 1) {
        const auto triple = static_cast<unsigned char>(data[i]) << 16;
        encoded.push_back(alphabet[(triple >> 18) & 0x3F]);
        encoded.push_back(alphabet[(triple >> 12) & 0x3F]);
        encoded.append("==");
    } else if (remaining == 2) {
        const auto triple = (static_cast<unsigned char>(data[i]) << 16) |
                            (static_cast<unsigned char>(data[i + 1]) << 8);
        encoded.push_back(alphabet[(triple >> 18) & 0x3F]);
        encoded.push_back(alphabet[(triple >> 12) & 0x3F]);
        encoded.push_back(alphabet[(triple >> 6) & 0x3F]);
        encoded.push_back('=');
    }
    return encoded;
}
