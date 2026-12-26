#include "MagicShopScreen.h"

#include <array>
#include <vector>

#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIDialogues.h"
#include "GUI/Widgets/ItemPopup.h"

#include "Utility/IndexedArray.h"

#include "HouseScreen.h"

static constexpr IndexedArray<ItemTreasureLevel, HOUSE_FIRST_MAGIC_SHOP, HOUSE_LAST_MAGIC_SHOP> magicShopVariationStandard = {{
    {HOUSE_MAGIC_SHOP_EMERALD_ISLAND,       ITEM_TREASURE_LEVEL_1},
    {HOUSE_MAGIC_SHOP_HARMONDALE,           ITEM_TREASURE_LEVEL_1},
    {HOUSE_MAGIC_SHOP_ERATHIA,              ITEM_TREASURE_LEVEL_2},
    {HOUSE_MAGIC_SHOP_TULAREAN_FOREST,      ITEM_TREASURE_LEVEL_2},
    {HOUSE_MAGIC_SHOP_DEYJA,                ITEM_TREASURE_LEVEL_4},
    {HOUSE_MAGIC_SHOP_BRACADA_DESERT,       ITEM_TREASURE_LEVEL_4},
    {HOUSE_MAGIC_SHOP_CELESTE,              ITEM_TREASURE_LEVEL_3},
    {HOUSE_MAGIC_SHOP_PIT,                  ITEM_TREASURE_LEVEL_2},
    {HOUSE_MAGIC_SHOP_MOUNT_NIGHON,         ITEM_TREASURE_LEVEL_2},
    {HOUSE_MAGIC_SHOP_STONE_CITY,           ITEM_TREASURE_LEVEL_2},
    {HOUSE_39,                              ITEM_TREASURE_LEVEL_2},
    {HOUSE_40,                              ITEM_TREASURE_LEVEL_2},
    {HOUSE_41,                              ITEM_TREASURE_LEVEL_2}
}};

static constexpr IndexedArray<ItemTreasureLevel, HOUSE_FIRST_MAGIC_SHOP, HOUSE_LAST_MAGIC_SHOP> magicShopVariationSpecial = {{
    {HOUSE_MAGIC_SHOP_EMERALD_ISLAND,       ITEM_TREASURE_LEVEL_2},
    {HOUSE_MAGIC_SHOP_HARMONDALE,           ITEM_TREASURE_LEVEL_2},
    {HOUSE_MAGIC_SHOP_ERATHIA,              ITEM_TREASURE_LEVEL_3},
    {HOUSE_MAGIC_SHOP_TULAREAN_FOREST,      ITEM_TREASURE_LEVEL_3},
    {HOUSE_MAGIC_SHOP_DEYJA,                ITEM_TREASURE_LEVEL_5},
    {HOUSE_MAGIC_SHOP_BRACADA_DESERT,       ITEM_TREASURE_LEVEL_5},
    {HOUSE_MAGIC_SHOP_CELESTE,              ITEM_TREASURE_LEVEL_4},
    {HOUSE_MAGIC_SHOP_PIT,                  ITEM_TREASURE_LEVEL_3},
    {HOUSE_MAGIC_SHOP_MOUNT_NIGHON,         ITEM_TREASURE_LEVEL_3},
    {HOUSE_MAGIC_SHOP_STONE_CITY,           ITEM_TREASURE_LEVEL_3},
    {HOUSE_39,                              ITEM_TREASURE_LEVEL_3},
    {HOUSE_40,                              ITEM_TREASURE_LEVEL_3},
    {HOUSE_41,                              ITEM_TREASURE_LEVEL_3}
}};

void MagicShopScreen::generateShopItems(bool isSpecial) {
    std::array<Item, 12> &itemArray = isSpecial ? pParty->specialItemsInShops[houseId()] : pParty->standartItemsInShops[houseId()];
    ItemTreasureLevel treasureLvl = isSpecial ? magicShopVariationSpecial[houseId()] : magicShopVariationStandard[houseId()];

    for (int i = 0; i < itemAmountInShop[buildingType()]; i++) {
        pItemTable->generateItem(treasureLvl, RANDOM_ITEM_MICS, &itemArray[i]);
        itemArray[i].SetIdentified();
    }

    pParty->InTheShopFlags[houseId()] = 0;
}

std::vector<DialogueId> MagicShopScreen::listShopLearnableSkills() {
    return {DIALOGUE_LEARN_ITEM_ID, DIALOGUE_LEARN_REPAIR};
}
