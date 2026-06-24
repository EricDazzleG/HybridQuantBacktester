#include <gtest/gtest.h>
#include "core/Types.h"
#include <type_traits>

TEST(MmapStructTest, SizeValidation) {
    // Assert structural layout size matches target (256 bytes)
    EXPECT_EQ(sizeof(Tick), 256);
}

TEST(MmapStructTest, AlignmentValidation) {
    // Assert struct is cache-aligned (64-byte alignment check)
    EXPECT_EQ(alignof(Tick), 64);
}

TEST(MmapStructTest, FieldOffsets) {
    // Assert offsets of specific fields to guarantee binary layout match
    EXPECT_EQ(offsetof(Tick, timestamp), 0);
    EXPECT_EQ(offsetof(Tick, symbol), 8);
    EXPECT_EQ(offsetof(Tick, bid_price), 16);
    EXPECT_EQ(offsetof(Tick, bid_volume), 56);
    EXPECT_EQ(offsetof(Tick, ask_price), 96);
    EXPECT_EQ(offsetof(Tick, ask_volume), 136);
    EXPECT_EQ(offsetof(Tick, last_trade_price), 176);
    EXPECT_EQ(offsetof(Tick, last_trade_volume), 184);
    EXPECT_EQ(offsetof(Tick, sequence_id), 192);
}
