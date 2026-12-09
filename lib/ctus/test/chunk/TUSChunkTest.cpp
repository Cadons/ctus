/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "chunk/TUSChunk.h"

TEST(TUSChunkTest, KeepsDataAndReportsTheSizeItWasGiven) {
    const std::vector<uint8_t> data = {1, 2, 3, 4};
    const TUS::Chunk::TUSChunk chunk(data, data.size());

    EXPECT_EQ(chunk.getData(), data);
    EXPECT_EQ(chunk.getChunkSize(), data.size());
}
