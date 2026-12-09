/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */
#ifndef INCLUDE_CHUNK_TUSCHUNK_H_
#define INCLUDE_CHUNK_TUSCHUNK_H_

#include <vector>
#include <cstdint>
#include "ctus.h"


namespace TUS::Chunk {
    /**
     * @class TUSChunk
     * @brief Represents a chunk of a TUS file.
     *
     * This class represents a chunk of a TUS file. A chunk is a part of a file
     * that is uploaded to the server in a single request.
     */
    class EXPORT_CTUS TUSChunk {
    public:
        /**
         * @brief Construct a TUSChunk object.
         *
         * @param data The data of the chunk.
         * @param chunkSize The size of the chunk in bytes.
         */
        TUSChunk(std::vector<uint8_t> data, size_t chunkSize);

        /**
         * @brief Get the data of the chunk.
         *
         * @return The data of the chunk.
         */
        [[nodiscard]] std::vector<uint8_t> getData() const;

        /**
         * @brief Get the size of the chunk.
         *
         * @return The size of the chunk in bytes.
         */
        [[nodiscard]] size_t getChunkSize() const;

    private:
        std::vector<uint8_t> m_data;
        size_t m_chunkSize;
    };
} // namespace Model


#endif  // INCLUDE_CHUNK_TUSCHUNK_H_
