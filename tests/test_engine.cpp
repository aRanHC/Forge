#include <gtest/gtest.h>
#include "mhr/engine.hpp"

#include <cstring>

// Test parseSlotData with a crafted memory buffer
TEST(EngineParseSlotData, ParsesValidSlots) {
    // Create a buffer with 2 slots, each 8 bytes:
    // slot 0: itemId=100 (offset 0), quantity=42 (offset 4)
    // slot 1: itemId=200 (offset 0), quantity=5  (offset 4)
    std::vector<uint8_t> buffer(16, 0);
    int32_t itemId0 = 100, qty0 = 42;
    int32_t itemId1 = 200, qty1 = 5;
    std::memcpy(buffer.data(), &itemId0, 4);
    std::memcpy(buffer.data() + 4, &qty0, 4);
    std::memcpy(buffer.data() + 8, &itemId1, 4);
    std::memcpy(buffer.data() + 12, &qty1, 4);

    auto slots = mhr::Engine::parseSlotData(buffer, 8, 0, 4);

    ASSERT_EQ(slots.size(), 2);
    EXPECT_EQ(slots[0].slotIndex, 0);
    EXPECT_EQ(slots[0].itemId, 100);
    EXPECT_EQ(slots[0].quantity, 42);
    EXPECT_EQ(slots[1].slotIndex, 1);
    EXPECT_EQ(slots[1].itemId, 200);
    EXPECT_EQ(slots[1].quantity, 5);
}

TEST(EngineParseSlotData, SkipsEmptySlots) {
    // Slot with itemId=0 should be skipped
    std::vector<uint8_t> buffer(16, 0); // all zeros = all empty
    int32_t qty99 = 99;
    std::memcpy(buffer.data() + 4, &qty99, 4); // qty 99 but id=0

    auto slots = mhr::Engine::parseSlotData(buffer, 8, 0, 4);

    EXPECT_TRUE(slots.empty());
}

TEST(EngineParseSlotData, EmptyBufferReturnsEmpty) {
    std::vector<uint8_t> buffer;
    auto slots = mhr::Engine::parseSlotData(buffer, 8, 0, 4);
    EXPECT_TRUE(slots.empty());
}

TEST(EngineParseSlotData, ZeroStrideReturnsEarly) {
    std::vector<uint8_t> buffer(100, 0xFF);
    auto slots = mhr::Engine::parseSlotData(buffer, 0, 0, 4);
    EXPECT_TRUE(slots.empty());
}

TEST(EngineListProcesses, ReturnsProcessList) {
    auto processes = mhr::Engine::listProcesses();
    // Must find at least one process (the test runner itself is a process)
    EXPECT_FALSE(processes.empty());

    // Check each entry has expected fields
    for (const auto& p : processes) {
        EXPECT_GT(p.pid, 0u);
        EXPECT_FALSE(p.name.empty());
    }
}

TEST(Engine, NotAttachedInitially) {
    mhr::Engine engine;
    EXPECT_FALSE(engine.isAttached());
}
