#include "Testing/Game/GameTest.h"

#include "Engine/Objects/Inventory.h"

GAME_TEST(Inventory, Initialization) {
    // Sanity checks for Inventory construction.
    Inventory inventory(Sizei(5, 5), 50);
    EXPECT_EQ(inventory.gridSize(), Sizei(5, 5));
    EXPECT_EQ(inventory.size(), 0);
    EXPECT_EQ(inventory.capacity(), 50);
}

GAME_TEST(Inventory, Storage) {
    // Checking that adding an item to grid works and provides expected results.
    Inventory inventory(Sizei(5, 5), Inventory::MAX_ITEMS);

    Item sword;
    sword.itemId = ItemId(1); // Longsword.
    EXPECT_TRUE(inventory.canAdd(Pointi(0, 0), sword));

    InventoryEntry storedSword = inventory.add(Pointi(0, 0), sword);
    ASSERT_TRUE(storedSword);
    EXPECT_EQ(storedSword->itemId, ItemId(1));
    EXPECT_EQ(storedSword.zone(), INVENTORY_ZONE_GRID);
    EXPECT_EQ(storedSword.slot(), ITEM_SLOT_INVALID);
    EXPECT_EQ(storedSword.geometry(), Recti(Pointi(0, 0), sword.inventorySize()));
    EXPECT_EQ(inventory.size(), 1);
}

GAME_TEST(Inventory, StorageCells) {
    // Checking that items properly occupy grid cells.
    if (gameType() != GAME_TYPE_MM7) GTEST_SKIP() << "Requires --data-path pointing at an MM7 install.";
    Inventory inventory(Sizei(9, 9), Inventory::MAX_ITEMS);

    Item helm;
    helm.itemId = ITEM_FULL_HELM; // Size = 2x2.
    inventory.add(Pointi(2, 2), helm);

    for (int x = 0; x < 9; x++) {
        for (int y = 0; y < 9; y++) {
            Pointi pos(x, y);
            EXPECT_EQ(inventory.canAdd(pos, Sizei(1, 1)), !Recti(Pointi(2, 2), Sizei(2, 2)).contains(pos));
        }
    }
}

GAME_TEST(Inventory, CrazyBigItem) {
    // Checking that we can add an item with size == inventory size.
    if (gameType() != GAME_TYPE_MM7) GTEST_SKIP() << "Requires --data-path pointing at an MM7 install.";
    Inventory inventory(Sizei(2, 2), Inventory::MAX_ITEMS);

    Item helm;
    helm.itemId = ITEM_FULL_HELM; // Size = 2x2, fills whole inventory.
    inventory.add(Pointi(0, 0), helm);

    for (int x = 0; x < 2; x++)
        for (int y = 0; y < 2; y++)
            EXPECT_EQ(inventory.canAdd(Pointi(x, y), Sizei(1, 1)), false);
}

GAME_TEST(Inventory, StorageFull) {
    // Checking that we can't add items to an inventory that's full.
    if (gameType() != GAME_TYPE_MM7) GTEST_SKIP() << "Requires --data-path pointing at an MM7 install.";
    Inventory inventory(Sizei(1, 1), 1);

    Item ring;
    ring.itemId = ITEM_BRASS_RING;

    InventoryEntry storedRing = inventory.add(Pointi(0, 0), ring);
    EXPECT_EQ(storedRing->itemId, ITEM_BRASS_RING);

    EXPECT_FALSE(inventory.canAdd(Pointi(0, 0), Sizei(1, 1)));
    EXPECT_FALSE(inventory.findSpace(Sizei(1, 1)));
    EXPECT_EQ(inventory.size(), inventory.capacity());
    EXPECT_FALSE(inventory.canEquip(ITEM_SLOT_RING1));
    EXPECT_FALSE(inventory.canStash());
}

GAME_TEST(Inventory, Equipment) {
    // Checking that equipping items works and provides expected results.
    Inventory inventory(Sizei(5, 5), Inventory::MAX_ITEMS);
    Item ring;
    ring.itemId = ItemId(137); // Bronze Ring.

    EXPECT_TRUE(inventory.canEquip(ITEM_SLOT_RING1));
    InventoryEntry equippedRing = inventory.equip(ITEM_SLOT_RING1, ring);
    ASSERT_TRUE(equippedRing);
    EXPECT_EQ(equippedRing->itemId, ItemId(137));
    EXPECT_EQ(equippedRing.zone(), INVENTORY_ZONE_EQUIPMENT);
    EXPECT_EQ(equippedRing.slot(), ITEM_SLOT_RING1);
    EXPECT_TRUE(equippedRing.geometry().isEmpty());
    EXPECT_EQ(inventory.size(), 1);
}

GAME_TEST(Inventory, Stashing) {
    // Checking that stashing items works and provides expected results.
    Inventory inventory(Sizei(5, 5), Inventory::MAX_ITEMS);
    Item ring;
    ring.itemId = ItemId(137); // Bronze Ring.

    EXPECT_TRUE(inventory.canStash());
    InventoryEntry buriedRing = inventory.stash(ring);
    ASSERT_TRUE(buriedRing);
    EXPECT_EQ(buriedRing->itemId, ItemId(137));
    EXPECT_EQ(buriedRing.zone(), INVENTORY_ZONE_STASH);
    EXPECT_EQ(buriedRing.slot(), ITEM_SLOT_INVALID);
    EXPECT_TRUE(buriedRing.geometry().isEmpty());
    EXPECT_EQ(inventory.size(), 1);
}

GAME_TEST(Inventory, TakeItem) {
    // Checking that taking an item from inventory works.
    Inventory inventory(Sizei(5, 5), Inventory::MAX_ITEMS);
    Item sword;
    sword.itemId = ItemId(1); // Longsword.

    InventoryEntry equippedSword = inventory.equip(ITEM_SLOT_MAIN_HAND, sword);
    Item returnedSword = inventory.take(equippedSword);
    EXPECT_EQ(returnedSword.itemId, ItemId(1));
    EXPECT_EQ(inventory.size(), 0);
    EXPECT_FALSE(inventory.entry(ITEM_SLOT_MAIN_HAND));
}

GAME_TEST(Inventory, AddOrder) {
    // MM7 adds items to inventory by columns, so we check that our code does the same.
    if (gameType() != GAME_TYPE_MM7) GTEST_SKIP() << "Requires --data-path pointing at an MM7 install.";
    Inventory inventory(Sizei(5, 5), Inventory::MAX_ITEMS);

    InventoryEntry ring0 = inventory.add(Item(ITEM_BRASS_RING));
    InventoryEntry ring1 = inventory.add(Item(ITEM_ANGELS_RING));
    InventoryEntry dagger = inventory.add(Item(ITEM_DAGGER));
    InventoryEntry sword = inventory.add(Item(ITEM_CRUDE_LONGSWORD));

    EXPECT_EQ(ring0.geometry(), Recti(0, 0, 1, 1));
    EXPECT_EQ(ring1.geometry(), Recti(0, 1, 1, 1));
    EXPECT_EQ(dagger.geometry(), Recti(0, 2, 1, 3));
    EXPECT_EQ(sword.geometry(), Recti(1, 0, 1, 5));
}

GAME_TEST(Inventory, EntryInvalidation) {
    // Checking that taking out an item from under an `InventoryEntry` invalidates the entry.
    if (gameType() != GAME_TYPE_MM7) GTEST_SKIP() << "Requires --data-path pointing at an MM7 install.";
    Inventory inventory;
    InventoryEntry entry = inventory.add(Pointi(0, 0), Item(ITEM_BRASS_RING));

    Item item = inventory.take(entry);
    EXPECT_EQ(item.itemId, ITEM_BRASS_RING);

    EXPECT_FALSE(entry);
    EXPECT_EQ(entry.geometry(), Recti());
    EXPECT_EQ(entry.slot(), ITEM_SLOT_INVALID);
    EXPECT_EQ(entry.zone(), INVENTORY_ZONE_INVALID);
}

GAME_TEST(Inventory, StorageCellsMM8) {
    REQUIRE_MM8();
    // Checking that items properly occupy grid cells.
    Inventory inventory(Sizei(9, 9), Inventory::MAX_ITEMS);

    Item helm;
    helm.itemId = ItemId(111); // Full Helm.
    inventory.add(Pointi(2, 2), helm);

    Recti helmRect(Pointi(2, 2), helm.inventorySize());
    for (int x = 0; x < 9; x++) {
        for (int y = 0; y < 9; y++) {
            Pointi pos(x, y);
            EXPECT_EQ(inventory.canAdd(pos, Sizei(1, 1)), !helmRect.contains(pos));
        }
    }
}

GAME_TEST(Inventory, CrazyBigItemMM8) {
    REQUIRE_MM8();
    // Checking that we can add an item with size == inventory size.
    Item helm;
    helm.itemId = ItemId(111); // Full Helm.
    Sizei helmSize = helm.inventorySize();

    Inventory inventory(helmSize, Inventory::MAX_ITEMS);
    inventory.add(Pointi(0, 0), helm); // Fills the whole inventory.

    for (int x = 0; x < helmSize.w; x++)
        for (int y = 0; y < helmSize.h; y++)
            EXPECT_EQ(inventory.canAdd(Pointi(x, y), Sizei(1, 1)), false);
}

GAME_TEST(Inventory, StorageFullMM8) {
    REQUIRE_MM8();
    // Checking that we can't add items to an inventory that's full.
    Item ring;
    ring.itemId = ItemId(137); // Bronze Ring.

    // Grid sized to exactly fit one ring, so that adding it fills the inventory to capacity.
    Inventory inventory(ring.inventorySize(), 1);

    InventoryEntry storedRing = inventory.add(Pointi(0, 0), ring);
    EXPECT_EQ(storedRing->itemId, ItemId(137));

    EXPECT_FALSE(inventory.canAdd(Pointi(0, 0), Sizei(1, 1)));
    EXPECT_FALSE(inventory.findSpace(Sizei(1, 1)));
    EXPECT_EQ(inventory.size(), inventory.capacity());
    EXPECT_FALSE(inventory.canEquip(ITEM_SLOT_RING1));
    EXPECT_FALSE(inventory.canStash());
}

GAME_TEST(Inventory, AddOrderMM8) {
    REQUIRE_MM8();
    // MM7 adds items to inventory by columns, so we check that our code does the same.
    Inventory inventory(Sizei(5, 5), Inventory::MAX_ITEMS);

    Item ring0Item(ItemId(137)); // Bronze Ring.
    Item ring1Item(ItemId(138)); // Gold Ring.
    Item daggerItem(ItemId(21)); // Crude Dagger.
    Item swordItem(ItemId(1)); // Longsword.

    InventoryEntry ring0 = inventory.add(ring0Item);
    InventoryEntry ring1 = inventory.add(ring1Item);
    InventoryEntry dagger = inventory.add(daggerItem);
    InventoryEntry sword = inventory.add(swordItem);

    EXPECT_EQ(ring0.geometry(), Recti(Pointi(0, 0), ring0Item.inventorySize()));
    EXPECT_EQ(ring1.geometry(), Recti(Pointi(0, ring0Item.inventorySize().h), ring1Item.inventorySize()));
    EXPECT_EQ(dagger.geometry(), Recti(Pointi(0, 2), daggerItem.inventorySize()));
    EXPECT_EQ(sword.geometry(), Recti(Pointi(1, 0), swordItem.inventorySize()));
}

GAME_TEST(Inventory, EntryInvalidationMM8) {
    REQUIRE_MM8();
    // Checking that taking out an item from under an `InventoryEntry` invalidates the entry.
    Item ring(ItemId(137)); // Bronze Ring.
    Inventory inventory(ring.inventorySize(), Inventory::MAX_ITEMS);
    InventoryEntry entry = inventory.add(Pointi(0, 0), ring);

    Item item = inventory.take(entry);
    EXPECT_EQ(item.itemId, ItemId(137));

    EXPECT_FALSE(entry);
    EXPECT_EQ(entry.geometry(), Recti());
    EXPECT_EQ(entry.slot(), ITEM_SLOT_INVALID);
    EXPECT_EQ(entry.zone(), INVENTORY_ZONE_INVALID);
}
