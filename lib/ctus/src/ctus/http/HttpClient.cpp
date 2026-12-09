/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include <iostream>
#include <sstream>
#include <stdexcept>
#include "http/HttpClient.h"
#include "http/HeaderUtility.h"
#include "http/Request.h"

using TUS::Http::HeaderUtility;
using TUS::Http::HttpClient;
using TUS::Http::HttpMethod;
using TUS::Http::IHttpClient;
using TUS::Http::Request;

HttpClient::HttpClient()
= default;

HttpClient::HttpClient(std::unique_ptr<TUS::Logging::ILogger> logger) : m_logger(std::move(logger)) {
}

HttpClient::~HttpClient()
= default;

size_t HttpClient::writeDataCallback(void *ptr, size_t size, size_t nmemb, std::string *data) {
    if (ptr == nullptr || size == 0 || nmemb == 0) {
        // Potrebbe indicare la fine della trasmissione
        return 0;
    }
    data->append(reinterpret_cast<char *>(ptr), size * nmemb);
    return size * nmemb;
}

int HttpClient::progressCallback(void *clientp, double dltotal, double dlnow, double ultotal, double ulnow) {
    return 0;
}

std::string HttpClient::convertHttpMethodToString(HttpMethod method) {
    switch (method) {
        case HttpMethod::_GET:
            return "GET";
        case HttpMethod::_POST:
            return "POST";
        case HttpMethod::_PUT:
            return "PUT";
        case HttpMethod::_PATCH:
            return "PATCH";
        case HttpMethod::_DELETE:
            return "DELETE";
        case HttpMethod::_HEAD:
            return "HEAD";
        case HttpMethod::_OPTIONS:
            return "OPTIONS";
        default:
            return "GET";
    }
}

int TUS::Http::HttpClient::getHttpReturnCode(const std::string &header) {
    size_t pos = header.find("HTTP/1.1 ");
    if (pos != std::string::npos) {
        std::istringstream iss(header.substr(pos + 9));
        int status_code;
        iss >> status_code;
        return status_code;
    }
    return -1;
}

void HttpClient::setupCURLRequest(CURL *curl, HttpMethod method,
                                  const Request &request) const {
    string methodStr = convertHttpMethodToString(method);
    Progress progress{};
    // TLS: verify the server certificate and host name unless the caller explicitly opted out.
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, m_verifyTls ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, m_verifyTls ? 2L : 0L);
    if (!m_caInfo.empty()) {
        curl_easy_setopt(curl, CURLOPT_CAINFO, m_caInfo.c_str());
    }
    // Only allow HTTP(S), also on redirects, so a URL can never reach file://, ftp://, gopher://, ...
#if LIBCURL_VERSION_NUM >= 0x075500 // 7.85.0
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif
    curl_easy_setopt(curl, CURLOPT_URL, request.getUrl().c_str());
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, methodStr.c_str());
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &progress);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progressCallback);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    // timeout in seconds for the connection, if the connection is not established in 10 seconds the request will be aborted
    struct curl_slist *headers = nullptr;
    for (auto const &header: request.getHeaders()) {
        headers = curl_slist_append(headers, (header.first + ": " +
                                              header.second)
                                    .c_str());
    }
    if (!m_token.empty()) {
        headers = curl_slist_append(headers, ("Authorization: Bearer " +
                                              m_token)
                                    .c_str());
    }
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
}

void HttpClient::validateRequest(const Request &request, const std::string &methodName) {
    const std::string url = request.getUrl();
    if (!HeaderUtility::isAllowedUrl(url)) {
        throw std::runtime_error("Invalid URL for " + methodName +
                                 " request: only http:// and https:// URLs without control characters are allowed");
    }
    const list<string> badURLChars = {"<", ">", "#", "%", "{", "}", "|", "\\", "^", "~", "[", "]", "`"};
    for (auto const &badChar: badURLChars) {
        if (url.back() == badChar[0]) {
            throw std::runtime_error("Bad character (" + badChar + ")in URL\n" + url + " " + methodName);
        }
    }
    for (auto const &[name, value]: request.getHeaders()) {
        if (!HeaderUtility::isValidHeaderName(name)) {
            throw std::runtime_error("Invalid HTTP header name in " + methodName + " request");
        }
        if (!HeaderUtility::isValidHeaderValue(value)) {
            throw std::runtime_error("Invalid HTTP header value for '" + name + "' in " + methodName +
                                     " request: control characters are not allowed");
        }
    }
}

IHttpClient *HttpClient::sendRequest(HttpMethod method, const Request &request) {
    // Validate before allocating the curl handle, so a rejected request leaks nothing.
    validateRequest(request, convertHttpMethodToString(method));
    if (!m_token.empty() && HeaderUtility::isPlainHttpUrl(request.getUrl()) && !m_plainHttpTokenWarningLogged) {
        m_plainHttpTokenWarningLogged = true;
        if (m_logger != nullptr) {
            m_logger->warning("The bearer token is sent over plain HTTP and can be read on the network: use https://");
        }
    }
    if (CURL *curl = curl_easy_init(); curl != nullptr) {
        setupCURLRequest(curl, method, request);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeDataCallback);
        switch (method) {
            case HttpMethod::_HEAD:
                curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
                break;
            case HttpMethod::_POST:
            case HttpMethod::_PUT:
            case HttpMethod::_PATCH: {
                if (request.getBody().empty()) {
                    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
                } else {
                    m_buffer = std::make_shared<std::string>(request.getBody());
                    // this fix the issue of the data buffer that is deallocated before the request is performed
                    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, m_buffer->c_str());
                    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, request.getBody().size()); // set the size of the data
                }
                break;
            }
            default:
                break;
        }
        RequestTask requestTask(request, curl);
        m_requestsQueue.push(requestTask);
    } else {
        throw std::runtime_error("CURL initialization failed");
    }
    return (IHttpClient *) this;
}

IHttpClient *HttpClient::get(Request request) {
    if (request.getMethod() != HttpMethod::_GET) {
        throw std::runtime_error("Method not allowed");
    }
    return sendRequest(HttpMethod::_GET, request);
}

IHttpClient *HttpClient::post(Request request) {
    if (request.getMethod() != HttpMethod::_POST) {
        throw std::runtime_error("Method not allowed");
    }
    return sendRequest(HttpMethod::_POST, request);
}

IHttpClient *HttpClient::put(Request request) {
    if (request.getMethod() != HttpMethod::_PUT) {
        throw std::runtime_error("Method not allowed");
    }
    return sendRequest(HttpMethod::_PUT, request);
}

IHttpClient *HttpClient::patch(Request request) {
    if (request.getMethod() != HttpMethod::_PATCH) {
        throw std::runtime_error("Method not allowed");
    }
    return sendRequest(HttpMethod::_PATCH, request);
}

IHttpClient *HttpClient::del(Request request) {
    if (request.getMethod() != HttpMethod::_DELETE) {
        throw std::runtime_error("Method not allowed");
    }
    return sendRequest(HttpMethod::_DELETE, request);
}

IHttpClient *HttpClient::head(Request request) {
    if (request.getMethod() != HttpMethod::_HEAD) {
        throw std::runtime_error("Method not allowed");
    }
    return sendRequest(HttpMethod::_HEAD, request);
}

IHttpClient *HttpClient::options(Request request) {
    if (request.getMethod() != HttpMethod::_OPTIONS) {
        throw std::runtime_error("Method not allowed");
    }
    return sendRequest(HttpMethod::_OPTIONS, request);
}

IHttpClient *HttpClient::abortAll() { {
        // Lock the mutex for queue operations
        std::lock_guard<std::mutex> lock(m_queueMutex);

        while (!m_requestsQueue.empty()) {
            curl_easy_cleanup(m_requestsQueue.front().curl);
            m_requestsQueue.pop();
        }
    }
    m_abort = true;
    return (IHttpClient *) this;
}

IHttpClient *HttpClient::execute() {
    while (true) {
        CURL *curl = nullptr; {
            // Lock the mutex for queue operations
            std::lock_guard<std::mutex> lock(m_queueMutex);

            if (m_abort) {
                // If abort is requested, clean up all remaining requests
                while (!m_requestsQueue.empty()) {
                    curl = m_requestsQueue.front().curl;
                    curl_easy_cleanup(curl);
                    m_requestsQueue.pop();
                }
                m_abort = false; // Reset the abort flag after cleaning up
                return this;
            }

            // If the queue is empty, break the loop
            if (m_requestsQueue.empty()) {
                break;
            }

            // Get the next request's curl handle from the queue
            curl = m_requestsQueue.front().curl;
        }

        // Buffers for the response and headers
        std::string responseHeader;
        std::string buffer;

        // Set CURL options for writing the response and headers
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buffer);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &responseHeader);

        // Lock the mutex again before accessing the queue
        {
            std::lock_guard<std::mutex> lock(m_queueMutex);
            if (curl == nullptr) {
                continue;
            }
            // Perform the CURL request
            CURLcode res = curl_easy_perform(curl);

            if (res != CURLE_OK) {
                // Log the error and invoke the error callback
                if (m_logger != nullptr) {
                    m_logger->error("CURL error: " + std::string(curl_easy_strerror(res)));
                }

                m_requestsQueue.front().getOnErrorCallback()(responseHeader, buffer);
            } else {
                int returnCode = getHttpReturnCode(responseHeader);
                if (returnCode >= 400) {
                    std::cerr << "Http Error: " << returnCode << std::endl;
                    m_requestsQueue.front().getOnErrorCallback()(responseHeader, buffer);
                } else {
                    // Success: invoke the success callback
                    m_requestsQueue.front().getOnSuccessCallback()(responseHeader, buffer);
                }
            }

            // Clean up the CURL handle after completing the request
            curl_easy_cleanup(curl);
            m_requestsQueue.pop(); // Safely remove the completed request
        }
    }

    return this;
}

void TUS::Http::HttpClient::setAuthorization(const std::string &token) {
    if (!HeaderUtility::isValidHeaderValue(token)) {
        throw std::invalid_argument("Invalid bearer token: control characters are not allowed");
    }
    m_token = token;
}

void TUS::Http::HttpClient::setTlsVerification(bool verify) {
    m_verifyTls = verify;
    if (!verify && m_logger != nullptr) {
        m_logger->warning("TLS certificate verification is disabled: the connection is not protected "
            "against man-in-the-middle attacks");
    }
}

bool TUS::Http::HttpClient::isTlsVerificationEnabled() const {
    return m_verifyTls;
}

void TUS::Http::HttpClient::setCaInfo(const std::string &caBundlePath) {
    m_caInfo = caBundlePath;
}

bool TUS::Http::HttpClient::isAuthenticated() {
    return !m_token.empty();
}
