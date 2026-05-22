#include <gtest/gtest.h>
#include "mhr/offset_db.hpp"

TEST(OffsetDatabase, LookupKnownVersion) {
    auto ver = mhr::OffsetDatabase::instance().lookup("16.0.0");
    ASSERT_TRUE(ver.has_value());
    EXPECT_EQ(ver->version, "16.0.0");
}

TEST(OffsetDatabase, LookupUnknownVersion) {
    auto ver = mhr::OffsetDatabase::instance().lookup("99.99.99");
    EXPECT_FALSE(ver.has_value());
}

TEST(OffsetDatabase, AllVersionsNotEmpty) {
    auto versions = mhr::OffsetDatabase::instance().allVersions();
    EXPECT_FALSE(versions.empty());
}

TEST(OffsetDatabase, SingletonReturnsSameInstance) {
    auto& a = mhr::OffsetDatabase::instance();
    auto& b = mhr::OffsetDatabase::instance();
    EXPECT_EQ(&a, &b);
}
