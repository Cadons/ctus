/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */
#include <gtest/gtest.h>
#include <filesystem>
#include <stdexcept>

#include "cache/CacheRepository.h"
#include "cache/PrivateStorage.h"
#include "exceptions/TUSException.h"

namespace fs = std::filesystem;
using TUS::Cache::PrivateStorage;

namespace {
    bool isInside(const fs::path &child, const fs::path &parent) {
        const auto rel = fs::weakly_canonical(child).lexically_relative(fs::weakly_canonical(parent));
        return !rel.empty() && *rel.begin() != "..";
    }

#ifndef _WIN32
    bool isPrivate(const fs::path &dir) {
        const auto perms = fs::status(dir).permissions();
        return (perms & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none;
    }
#endif
} // namespace

TEST(PrivateStorageTest, SanitizePathComponent) {
    EXPECT_EQ(PrivateStorage::sanitizePathComponent("test-app"), "test-app");
    EXPECT_EQ(PrivateStorage::sanitizePathComponent("c52cb3d0-2ac4-4eb4-8d3a-2b9919389a2e"),
              "c52cb3d0-2ac4-4eb4-8d3a-2b9919389a2e");
    EXPECT_EQ(PrivateStorage::sanitizePathComponent("../../etc"), ".._.._etc");
    EXPECT_EQ(PrivateStorage::sanitizePathComponent("a/b\\c d"), "a_b_c_d");
    EXPECT_THROW(PrivateStorage::sanitizePathComponent(""), std::invalid_argument);
    EXPECT_THROW(PrivateStorage::sanitizePathComponent("."), std::invalid_argument);
    EXPECT_THROW(PrivateStorage::sanitizePathComponent(".."), std::invalid_argument);
    EXPECT_THROW(PrivateStorage::sanitizePathComponent(std::string(129, 'a')), std::invalid_argument);
}

TEST(PrivateStorageTest, AppDirectoryIsPrivateAndNotInSharedTemp) {
    const fs::path dir = PrivateStorage::appDirectory("private-storage-test");
    EXPECT_TRUE(fs::is_directory(dir));
    EXPECT_TRUE(isInside(dir, PrivateStorage::baseDirectory()));
    EXPECT_EQ(dir.filename(), "private-storage-test");
#ifndef _WIN32
    EXPECT_TRUE(isPrivate(dir));
    EXPECT_TRUE(isPrivate(PrivateStorage::baseDirectory()));
#endif
    fs::remove_all(dir);
}

TEST(PrivateStorageTest, AppNameCannotEscapeBaseDirectory) {
    const fs::path dir = PrivateStorage::appDirectory("../../escape-test");
    EXPECT_TRUE(isInside(dir, PrivateStorage::baseDirectory()));
    fs::remove_all(dir);
}

#ifndef _WIN32
TEST(PrivateStorageTest, ExistingDirectoryPermissionsAreRestricted) {
    const fs::path dir = PrivateStorage::appDirectory("perm-test") / "open";
    fs::create_directory(dir);
    fs::permissions(dir, fs::perms::all);
    PrivateStorage::ensurePrivateDirectory(dir);
    EXPECT_TRUE(isPrivate(dir));
    fs::remove_all(dir.parent_path());
}

TEST(PrivateStorageTest, SymlinkIsRefused) {
    const fs::path work = PrivateStorage::appDirectory("symlink-test");
    const fs::path target = work / "target";
    const fs::path link = work / "link";
    fs::create_directory(target);
    fs::create_directory_symlink(target, link);
    EXPECT_THROW(PrivateStorage::ensurePrivateDirectory(link), TUS::Exceptions::TUSException);
    fs::remove_all(work);
}
#endif

TEST(PrivateStorageTest, CacheFileIsStoredInPrivateDirectory) {
    auto repository = TUS::Cache::CacheRepository::create("cache-location-test", true);
    EXPECT_TRUE(repository->save());
    const fs::path cacheFile = PrivateStorage::appDirectory("cache-location-test") / ".cache.json";
    EXPECT_TRUE(fs::exists(cacheFile));
    EXPECT_FALSE(fs::exists(cacheFile.string() + ".tmp"));
    EXPECT_FALSE(fs::exists(fs::temp_directory_path() / "cache-location-test" / ".cache.json"));
    repository.reset();
    fs::remove_all(cacheFile.parent_path());
}
