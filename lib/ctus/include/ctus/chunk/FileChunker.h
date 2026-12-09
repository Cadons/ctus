/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */
#ifndef INCLUDE_CHUNK_FILECHUNKER_H_
#define INCLUDE_CHUNK_FILECHUNKER_H_

#include <string>
#include <filesystem>

#include "IFileChunker.h"
#include "TUSChunk.h"
#include "verifiers/IFileVerifier.h"

#include "ctus.h"



namespace TUS::Chunk {
    /**
     * @brief This class is responsible for chunking a file into multiple chunks.
     * The chunks are stored in a temporary directory and can be loaded from there.
     * The class also provides methods to remove the chunk files and to get the temporary directory.
     * To get the chunks, the loadChunks method must be called and you can get the chunks with the getChunks method,
     * which returns a vector of TUSChunk objects.
     */
    class EXPORT_CTUS FileChunker : public IFileChunker<TUSChunk>, public FileVerifier::IFileVerifier {
    private:
        const std::string CHUNK_FILE_NAME_PREFIX = "_chunk_";
        const std::string CHUNK_FILE_EXTENSION = ".bin";
        const std::string m_appName;
        const std::string m_uuid;
        const std::filesystem::path m_tempDir;
        const std::filesystem::path m_filePath;
        int64_t m_chunkSize;
        std::vector<TUSChunk> m_chunks;
        int m_chunkNumber{};
        std::unique_ptr<FileVerifier::IFileVerifier> m_verifier;

        void calculateChunkSize();

    public:
        FileChunker(std::string appName, std::string uuid, std::filesystem::path filepath, int chunkSize = 0,
                    std::unique_ptr<FileVerifier::IFileVerifier> verifier = nullptr);

        ~FileChunker() override = default;

        bool loadChunks() override;

        bool removeChunkFiles() override;

        [[nodiscard]] std::filesystem::path getTemporaryDir() const override;

        [[nodiscard]] std::string getChunkFilename(int chunkNumber) const override;

        int chunkFile() override;

        void clearChunks() override;

        [[nodiscard]] std::vector<TUSChunk> getChunks() const override;

        [[nodiscard]] std::filesystem::path getChunkFilePath(int chunkNumber) const override;

        [[nodiscard]] size_t getChunkSize() const override;

        [[nodiscard]] int getChunkNumber() const override;

        [[nodiscard]] std::string hash(const std::vector<uint8_t> &buffer) const override;

        [[nodiscard]] bool verify(const std::vector<uint8_t> &buffer, const std::string &hash) const override;
    };
} // namespace TUS::Chunk


#endif // INCLUDE_CHUNK_FILECHUNKER_H_
