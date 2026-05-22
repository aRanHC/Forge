#include <gtest/gtest.h>
#include <QCoreApplication>
#include <QTemporaryFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "mhr/types.hpp"
#include "item_data_provider.hpp"

// Allow Qt types in GTest assertions
void PrintTo(const QString& s, std::ostream* os) { *os << s.toStdString(); }

class ItemDataProviderTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create a temporary JSON file with test data
        QJsonArray arr;
        QJsonObject item1;
        item1["id"] = 1;
        item1["name"] = "回复药";
        item1["category"] = "Consume";
        item1["rare"] = "Ra1";
        item1["maxCarry"] = 10;
        arr.append(item1);

        QJsonObject item2;
        item2["id"] = 2;
        item2["name"] = "火龙的鳞片";
        item2["category"] = "Material";
        item2["rare"] = "Ra5";
        item2["maxCarry"] = 99;
        arr.append(item2);

        QJsonObject item3;
        item3["id"] = 3;
        item3["name"] = "贯通弹";
        item3["category"] = "Ammo";
        item3["rare"] = "Ra2";
        item3["maxCarry"] = 60;
        arr.append(item3);

        QJsonDocument doc(arr);
        tmpFile_.open();
        tmpFile_.write(doc.toJson());
        tmpFile_.flush();
    }

    QTemporaryFile tmpFile_;
};

TEST_F(ItemDataProviderTest, LoadsValidJson) {
    ItemDataProvider provider;
    bool ok = provider.loadFromResource(tmpFile_.fileName());
    EXPECT_TRUE(ok);
    EXPECT_EQ(provider.itemCount(), 3);
}

TEST_F(ItemDataProviderTest, LookupExistingItem) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    auto* info = provider.lookup(1);
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(info->name, "回复药");
    EXPECT_EQ(info->category, "Consume");
}

TEST_F(ItemDataProviderTest, LookupMissingItem) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    auto* info = provider.lookup(99999);
    EXPECT_EQ(info, nullptr);
}

TEST_F(ItemDataProviderTest, CategoriesAreDistinct) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    auto cats = provider.categories();
    EXPECT_EQ(cats.size(), 3);
    EXPECT_TRUE(cats.contains("Consume"));
    EXPECT_TRUE(cats.contains("Material"));
    EXPECT_TRUE(cats.contains("Ammo"));
}

TEST_F(ItemDataProviderTest, MergeSlotsWithMetadata) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    std::vector<mhr::SlotEntry> slots = {
        {.slotIndex = 0, .itemId = 1, .quantity = 42},
        {.slotIndex = 1, .itemId = 2, .quantity = 5},
    };

    auto merged = provider.merge(slots);
    ASSERT_EQ(merged.size(), 2);
    EXPECT_EQ(merged[0].slot.quantity, 42);
    EXPECT_EQ(merged[0].info.name, "回复药");
    EXPECT_EQ(merged[1].info.category, "Material");
    EXPECT_FALSE(merged[0].dirty);
}

TEST_F(ItemDataProviderTest, MergeUnknownItemCreatesPlaceholder) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    std::vector<mhr::SlotEntry> slots = {
        {.slotIndex = 0, .itemId = 99999, .quantity = 1},
    };

    auto merged = provider.merge(slots);
    ASSERT_EQ(merged.size(), 1);
    EXPECT_TRUE(merged[0].info.name.find("Unknown_") == 0);
}

// Provide main (linked with GTest::gtest_main, but Qt needs argc/argv handled)
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
