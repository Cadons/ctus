/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */
#ifndef INCLUDE_CACHE_PRIVATESTORAGE_H_
#define INCLUDE_CACHE_PRIVATESTORAGE_H_

#include <filesystem>
#include <string>
#include <string_view>

#include "ctus.h"

namespace TUS::Cache {
    /**
     * @brief Locates and creates the per-user directories where ctus keeps its
     * upload cache and the temporary chunk files.
     *
     * The data is never written to a shared, predictable path in the system
     * temporary directory:
     * - Linux and other POSIX systems: $XDG_CACHE_HOME/ctus or ~/.cache/ctus
     * - macOS: ~/Library/Caches/ctus
     * - Windows: %LOCALAPPDATA%\\ctus
     * - fallback: <temp>/ctus-<uid>
     *
     * On POSIX systems the directories are created with mode 0700 and refused if
     * they are a symbolic link or belong to another user.
     */
    class EXPORT_CTUS PrivateStorage {
    public:
        /**
         * @brief Returns the private base directory of ctus (not created).
         */
        static std::filesystem::path baseDirectory();

        /**
         * @brief Returns the private directory of an application, creating it if needed.
         * @param appName The application name. It is sanitized with sanitizePathComponent().
         * @throws std::invalid_argument if appName is not usable as a directory name.
         * @throws TUS::Exceptions::TUSException if a directory is unsafe (symlink, other owner).
         */
        static std::filesystem::path appDirectory(std::string_view appName);

        /**
         * @brief Turns a value into a single, safe path component.
         * Characters other than [A-Za-z0-9._-] are replaced with '_', so the result can
         * never contain a path separator.
         * @throws std::invalid_argument if the value is empty, "." or "..", or longer than 128 characters.
         */
        static std::string sanitizePathComponent(std::string_view value);

        /**
         * @brief Creates a directory readable only by the current user, or checks an existing one.
         * On POSIX the directory is created with mode 0700. An existing directory must not be a
         * symbolic link and must belong to the current user; group/other permissions are removed.
         * The parent directory must exist.
         * @throws TUS::Exceptions::TUSException if the directory cannot be created or is unsafe.
         */
        static void ensurePrivateDirectory(const std::filesystem::path &directory);
    };
} // namespace TUS::Cache

#endif // INCLUDE_CACHE_PRIVATESTORAGE_H_
