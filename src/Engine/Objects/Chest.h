#pragma once

#include <vector>

#include "Engine/Objects/Item.h"
#include "Engine/Pid.h"

#include "ChestEnums.h"
#include "Inventory.h"

struct Chest {
    inline bool Initialized() const {
        return flags & CHEST_ITEMS_PLACED;
    }
    inline void SetInitialized(bool b) {
        if (b) {
            flags |= CHEST_ITEMS_PLACED;
        } else {
            flags &= ~CHEST_ITEMS_PLACED;
        }
    }
    inline bool Trapped() const { return flags & CHEST_TRAPPED; }

    static bool CanPlaceItemAt(int test_cell_position, ItemId item_id, int uChestID);
    static int FindFreeItemSlot(int uChestID);
    static int PutItemInChest(int a1, Item *a2, int uChestID);
    static void PlaceItemAt(unsigned int put_cell_pos, unsigned int uItemIdx, int uChestID);
    static void PlaceItems(int uChestID);

    /**
     * Opens a chest, setting off its trap if the active character fails to disarm it.
     *
     * @param uChestID                  Index into `vChests`.
     * @param objectPid                 Face or decoration the chest was opened through, or empty.
     * @return                          Whether the chest window opened.
     */
    static bool open(int uChestID, Pid objectPid);
    static void toggleFlag(int uChestID, ChestFlag uFlag, bool bValue);

    /**
     * @param mousePos                  Position on the screen.
     * @return                          Item under `mousePos` in the open chest, or an invalid entry if there is none.
     */
    static InventoryEntry entryAt(Pointi mousePos);
    static bool ChestUI_WritePointedObjectStatusString();
    static void OnChestLeftClick();
    static void GrabItem(bool all = false);

    uint16_t chestTypeId = 0;
    ChestFlags flags;

    ChestInventory inventory;
};

void RemoveItemAtChestIndex(int index);
void GenerateItemsInChest();

extern std::vector<Chest> vChests;
