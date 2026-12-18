/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include <gtest/gtest.h>
#include <fstream>
#include <boost/uuid/uuid_io.hpp>
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <nlohmann/json.hpp>

#include "cache/CacheRepository.h"

#include "cache/TUSFile.h"

using TUS::Cache::CacheRepository;
using TUS::Cache::TUSFile;

class CacheRepositoryTest : public ::testing::Test {
public:
    void SetUp() override {
        // Set up code here.
        //create test.txt file
        std::ofstream file(m_filePath);
        file << "test-app";
        file.close();

        cacheRepository = CacheRepository::create("test-app", true);
        cacheRepository->clearCache();
    }

    void TearDown() override {
        // Clean up code here.
        cacheRepository.reset();
    }

    const std::filesystem::path m_filePath = std::filesystem::current_path() / "test.txt";
    std::shared_ptr<CacheRepository> cacheRepository;
    const boost::uuids::uuid m_uuid = boost::uuids::random_generator()();
};

TEST_F(CacheRepositoryTest, add) {
    auto file = std::make_shared<TUSFile>(m_filePath, "http://localhost:1080/upload", "test-app",
                                                              m_uuid, "1234567890e39484");
    cacheRepository->add(file);
    auto result = cacheRepository->findByHash(file->getIdentificationHash());
    EXPECT_EQ(result->getIdentificationHash(), file->getIdentificationHash());
}

TEST_F(CacheRepositoryTest, remove) {
    auto file = std::make_shared<TUSFile>(m_filePath, "http://localhost:1080/upload", "test-app",
                                                              m_uuid, "1234567890e39484");
    cacheRepository->add(file);
    cacheRepository->remove(file);
    auto result = cacheRepository->findByHash(file->getIdentificationHash());
    EXPECT_EQ(result, nullptr);
}

TEST_F(CacheRepositoryTest, findByHash) {
    auto file = std::make_shared<TUSFile>(m_filePath, "http://localhost:1080/upload", "test-app",
                                                              m_uuid, "1234567890e39484");
    cacheRepository->add(file);
    auto result = cacheRepository->findByHash(file->getIdentificationHash());
    EXPECT_EQ(result->getIdentificationHash(), file->getIdentificationHash());
}

TEST_F(CacheRepositoryTest, findAll) {
    auto file = std::make_shared<TUSFile>(m_filePath, "http://localhost:1080/upload", "test-app",
                                                              m_uuid, "1234567890e39484");
    cacheRepository->add(file);
    auto result = cacheRepository->findAll();
    EXPECT_EQ(result.size(), 1);
    EXPECT_EQ(result[0]->getIdentificationHash(), file->getIdentificationHash());
}

TEST_F(CacheRepositoryTest, saveAndOpen) {
    auto file = std::make_shared<TUSFile>(m_filePath, "http://localhost:1080/upload", "test-app",
                                                              m_uuid, "1234567890e39484");
    EXPECT_EQ(file->getAppName(), "test-app");
    EXPECT_EQ(file->getFilePath(), m_filePath);
    EXPECT_EQ(file->getUploadUrl(), "http://localhost:1080/upload");
    cacheRepository->add(file);
    cacheRepository->save();
    cacheRepository->open();

    auto result = cacheRepository->findAll();
    EXPECT_EQ(result[0]->getAppName(), "test-app");
    EXPECT_EQ(result[0]->getFilePath(), m_filePath);
    EXPECT_EQ(result[0]->getUploadUrl(), "http://localhost:1080/upload");
    EXPECT_EQ(result.size(), 1);
    EXPECT_EQ(result[0]->getIdentificationHash(), file->getIdentificationHash());
}

TEST_F(CacheRepositoryTest, openCorruptJson) {
    std::filesystem::create_directories(std::filesystem::temp_directory_path() / "test-app");
    std::ofstream file(std::filesystem::temp_directory_path() / "test-app" / ".cache.json");
    file << "{invalid json}";
    file.close();
    EXPECT_FALSE(cacheRepository->open());
}

TEST_F(CacheRepositoryTest, openNonArrayJson) {
    std::filesystem::create_directories(std::filesystem::temp_directory_path() / "test-app");
    std::ofstream file(std::filesystem::temp_directory_path() / "test-app" / ".cache.json");
    file << "{\"key\":123}";
    file.close();
    EXPECT_FALSE(cacheRepository->open());
}

TEST_F(CacheRepositoryTest, openInvalidUuid) {
    nlohmann::json item;
    item["uuid"] = "not-a-uuid";
    item["filePath"] = m_filePath.string();
    item["hash"] = "test";
    item["appName"] = "test";
    item["uploadUrl"] = "test";
    item["tusId"] = "test";
    item["uploadOffset"] = 0;
    item["lastEdit"] = 0;
    item["resumeFrom"] = 0;
    item["chunkNumber"] = 0;
    std::filesystem::create_directories(std::filesystem::temp_directory_path() / "test-app");
    std::ofstream file(std::filesystem::temp_directory_path() / "test-app" / ".cache.json");
    file << nlohmann::json::array({item}).dump();
    file.close();
    EXPECT_TRUE(cacheRepository->open());
    EXPECT_TRUE(cacheRepository->findAll().empty());
}

TEST_F(CacheRepositoryTest, openWrongFieldType) {
    nlohmann::json item;
    item["uuid"] = boost::uuids::to_string(m_uuid);
    item["filePath"] = m_filePath.string();
    item["hash"] = "test";
    item["appName"] = "test";
    item["uploadUrl"] = "test";
    item["tusId"] = "test";
    item["uploadOffset"] = "not a number";
    item["lastEdit"] = 0;
    item["resumeFrom"] = 0;
    item["chunkNumber"] = 0;
    std::filesystem::create_directories(std::filesystem::temp_directory_path() / "test-app");
    std::ofstream file(std::filesystem::temp_directory_path() / "test-app" / ".cache.json");
    file << nlohmann::json::array({item}).dump();
    file.close();
    EXPECT_TRUE(cacheRepository->open());
    EXPECT_TRUE(cacheRepository->findAll().empty());
}
