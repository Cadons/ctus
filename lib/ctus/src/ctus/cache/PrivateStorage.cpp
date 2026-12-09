/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include "cache/PrivateStorage.h"

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

#include "exceptions/TUSException.h"

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

using TUS::Cache::PrivateStorage;
using TUS::Exceptions::TUSException;
namespace fs = std::filesystem;

namespace {
    constexpr auto DIRECTORY_NAME = "ctus";
    constexpr size_t MAX_COMPONENT_LENGTH = 128;

    /// Returns the value of an environment variable if it is set to an absolute path.
    fs::path absoluteEnvPath(const char *name) {
#ifdef _MSC_VER
#pragma warning(suppress : 4996) // getenv is fine here: the value is copied immediately
#endif
        const char *value = std::getenv(name);
        if (value == nullptr || *value == '\0') {
            return {};
        }
        fs::path path(value);
        return path.is_absolute() ? path : fs::path{};
    }
} // namespace

fs::path PrivateStorage::baseDirectory() {
#if defined(_WIN32)
    if (const fs::path localAppData = absoluteEnvPath("LOCALAPPDATA"); !localAppData.empty()) {
        return localAppData / DIRECTORY_NAME;
    }
    return fs::temp_directory_path() / DIRECTORY_NAME;
#else
#if defined(__APPLE__)
    if (const fs::path home = absoluteEnvPath("HOME"); !home.empty()) {
        return home / "Library" / "Caches" / DIRECTORY_NAME;
    }
#else
    if (const fs::path xdgCache = absoluteEnvPath("XDG_CACHE_HOME"); !xdgCache.empty()) {
        return xdgCache / DIRECTORY_NAME;
    }
    if (const fs::path home = absoluteEnvPath("HOME"); !home.empty()) {
        return home / ".cache" / DIRECTORY_NAME;
    }
#endif
    // No home directory: use a per-user directory in the temp dir; ensurePrivateDirectory()
    // refuses it if another user created it first.
    return fs::temp_directory_path() / (std::string(DIRECTORY_NAME) + "-" + std::to_string(::geteuid()));
#endif
}

std::string PrivateStorage::sanitizePathComponent(std::string_view value) {
    if (value.empty() || value == "." || value == ".." || value.size() > MAX_COMPONENT_LENGTH) {
        throw std::invalid_argument("Invalid name for a ctus directory: it must be 1-128 characters and not '.' or '..'");
    }
    std::string sanitized(value);
    for (char &ch: sanitized) {
        const auto c = static_cast<unsigned char>(ch);
        if (std::isalnum(c) == 0 && ch != '.' && ch != '_' && ch != '-') {
            ch = '_';
        }
    }
    return sanitized;
}

void PrivateStorage::ensurePrivateDirectory(const fs::path &directory) {
#ifdef _WIN32
    // %LOCALAPPDATA% is already restricted to the current user by its ACL.
    std::error_code ec;
    fs::create_directories(directory, ec);
    if (ec || !fs::is_directory(directory)) {
        throw TUSException("Unable to create directory " + directory.string());
    }
#else
    if (::mkdir(directory.c_str(), S_IRWXU) != 0 && errno != EEXIST) {
        throw TUSException("Unable to create directory " + directory.string() + ": " + std::strerror(errno));
    }
    struct stat info{};
    if (::lstat(directory.c_str(), &info) != 0) {
        throw TUSException("Unable to inspect directory " + directory.string() + ": " + std::strerror(errno));
    }
    if (!S_ISDIR(info.st_mode)) {
        throw TUSException("Refusing to use " + directory.string() + ": it is not a directory (symbolic link?)");
    }
    if (info.st_uid != ::geteuid()) {
        throw TUSException("Refusing to use " + directory.string() + ": it belongs to another user");
    }
    if ((info.st_mode & (S_IRWXG | S_IRWXO)) != 0 && ::chmod(directory.c_str(), S_IRWXU) != 0) {
        throw TUSException("Unable to restrict permissions of " + directory.string() + ": " + std::strerror(errno));
    }
#endif
}

fs::path PrivateStorage::appDirectory(std::string_view appName) {
    const std::string component = sanitizePathComponent(appName);
    const fs::path base = baseDirectory();
    if (const fs::path parent = base.parent_path(); !fs::exists(parent)) {
        fs::create_directories(parent); // e.g. ~/.cache on a fresh account
    }
    ensurePrivateDirectory(base);
    const fs::path appDir = base / component;
    ensurePrivateDirectory(appDir);
    return appDir;
}
