/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include <iostream>

#include "http/Request.h"
using TUS::Http::HttpMethod;
using TUS::Http::Request;


Request::Request() {
    this->url = "";
    this->body = "";
    this->method = HttpMethod::_GET;
    this->headers = map<std::string, std::string>();
    this->headers["Content-Type"] = "application/json";
    setOnSuccessCallback(defaultSuccessCallback());
    setOnErrorCallback(defaultErrorCallback());
}

Request::Request(const Request &request)=default;

Request::Request(std::string url) {
    this->url = std::move(url);
    this->body = "";
    this->method = HttpMethod::_GET;
    this->headers = map<std::string, std::string>();
    this->headers["Content-Type"] = "application/json";
    setOnSuccessCallback(defaultSuccessCallback());
    setOnErrorCallback(defaultErrorCallback());
}

Request::Request(std::string url, std::string body) {
    this->url = std::move(url);
    this->body = std::move(body);
    this->method = HttpMethod::_POST;
    this->headers = map<std::string, std::string>();
    this->headers["Content-Type"] = "application/json";
    setOnSuccessCallback(defaultSuccessCallback());
    setOnErrorCallback(defaultErrorCallback());
}

Request::Request(std::string url, std::string body, HttpMethod method) {
    this->url = std::move(url);
    this->body = std::move(body);
    this->method = method;
    this->headers = map<std::string, std::string>();
    this->headers["Content-Type"] = "application/json";
    setOnSuccessCallback(defaultSuccessCallback());
    setOnErrorCallback(defaultErrorCallback());
}

Request::Request(std::string url, std::string body, HttpMethod method, map<std::string, std::string> headers) {
    this->url = std::move(url);
    this->body = std::move(body);
    this->method = method;
    this->headers = std::move(headers);
    if (!this->headers.contains("Content-Type")) {
        this->headers["Content-Type"] = "application/json";
    }
    setOnSuccessCallback(defaultSuccessCallback());
    setOnErrorCallback(defaultErrorCallback());
}

Request::Request(std::string url, std::string body, HttpMethod method, map<std::string, std::string> headers,
                 SuccessCallback onSuccessCallback) {
    this->url = std::move(url);
    this->body = std::move(body);
    this->method = method;
    this->headers = std::move(headers);
    if (!this->headers.contains("Content-Type")) {
        this->headers["Content-Type"] = "application/json";
    }
    setOnSuccessCallback(std::move(onSuccessCallback));
    setOnErrorCallback(defaultErrorCallback());
}

Request::Request(std::string url, std::string body, HttpMethod method, map<std::string, std::string> headers,
                 SuccessCallback onSuccessCallback, ErrorCallback onErrorCallback) {
    this->url = std::move(url);
    this->body = std::move(body);
    this->method = method;
    this->headers = std::move(headers);
    if (!this->headers.contains("Content-Type")) {
        this->headers["Content-Type"] = "application/json";
    }
    setOnSuccessCallback(std::move(onSuccessCallback));
    setOnErrorCallback(std::move(onErrorCallback));
}


Request &Request::operator=(const Request &request) {
    this->url = request.url;
    this->body = request.body;
    this->method = request.method;
    this->headers = request.headers;
    setOnSuccessCallback(request.getOnSuccessCallback());
    setOnErrorCallback(request.getOnErrorCallback());
    return *this;
}

void Request::addHeader(const std::string &key, const std::string &value) {
    this->headers[key] = value;
}

void Request::autorizationHeader(const std::string &berearToken) {
    this->headers["Authorization"] = "Bearer " + berearToken;
}

std::string Request::getUrl() const {
    return this->url;
}

std::string Request::getBody() const {
    return this->body;
}

HttpMethod Request::getMethod() const {
    return this->method;
}

map<std::string, std::string> Request::getHeaders() const {
    return this->headers;
}

void Request::setOnSuccessCallback(SuccessCallback onSuccessCallback) {
    this->m_onSuccessCallback = std::move(onSuccessCallback);
}

void Request::setOnErrorCallback(ErrorCallback onErrorCallback) {
    this->m_onErrorCallback = std::move(onErrorCallback);
}

Request::SuccessCallback Request::getOnSuccessCallback() const {
    return this->m_onSuccessCallback;
}

Request::ErrorCallback Request::getOnErrorCallback() const {
    return this->m_onErrorCallback;
}

Request::SuccessCallback Request::defaultSuccessCallback() {
    return [](const std::string &header, const std::string &data) {
        std::cout << header << std::endl;
        std::cout << data << std::endl;
        std::cout << "Successful callback not implemented" << std::endl;
    };
}

Request::ErrorCallback Request::defaultErrorCallback() {
    return [](const std::string &, const std::string &) {
        std::cout << "Failed callback not implemented" << std::endl;
    };
}
