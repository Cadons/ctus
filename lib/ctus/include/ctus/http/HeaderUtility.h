/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */
#ifndef INCLUDE_HTTP_HEADERUTILITY_H_
#define INCLUDE_HTTP_HEADERUTILITY_H_

#include <string>
#include <string_view>

#include "ctus.h"

namespace TUS::Http {
    /**
     * @brief Helpers to build and validate HTTP request data safely.
     *
     * Header names and values, URLs and tokens can come from user-controlled
     * input (for example a file name). They are validated before they reach
     * libcurl, so a CR/LF in them cannot inject extra headers or split the
     * request.
     */
    class EXPORT_CTUS HeaderUtility {
    public:
        /**
         * @brief Checks that a header name is a valid RFC 9110 token.
         * @return true if the name is not empty and contains only token characters.
         */
        static bool isValidHeaderName(std::string_view name);

        /**
         * @brief Checks that a header value cannot break the header line.
         * @return true if the value contains no CR, LF, NUL or other control
         * characters (horizontal tab is allowed).
         */
        static bool isValidHeaderValue(std::string_view value);

        /**
         * @brief Checks that a URL uses the http or https scheme (case-insensitive)
         * and contains no control characters or spaces.
         */
        static bool isAllowedUrl(std::string_view url);

        /**
         * @brief Returns true if the URL uses the plain-text http scheme.
         */
        static bool isPlainHttpUrl(std::string_view url);

        /**
         * @brief Encodes data with standard Base64 (RFC 4648, with padding),
         * as required for the values of the tus Upload-Metadata header.
         */
        static std::string base64Encode(std::string_view data);
    };
} // namespace TUS::Http

#endif // INCLUDE_HTTP_HEADERUTILITY_H_
