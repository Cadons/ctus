/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include "chunk/TUSChunk.h"

#include <utility>

using TUS::Chunk::TUSChunk;

TUSChunk::TUSChunk(std::vector<uint8_t> data, size_t chunkSize)
    : m_data(std::move(data)), m_chunkSize(chunkSize) {
}

std::vector<uint8_t> TUSChunk::getData() const {
    return m_data;
}

size_t TUSChunk::getChunkSize() const {
    return m_chunkSize;
}



