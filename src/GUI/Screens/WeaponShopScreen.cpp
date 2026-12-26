#include "WeaponShopScreen.h"

#include <array>
#include <vector>

#include "Engine/Graphics/Image.h"
#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/ItemPopup.h"
#include "GUI/Widgets/ShopItemVariation.h"

#include "Utility/IndexedArray.h"

#include "HouseScreen.h"
#include "ShopScreen.h"

static constexpr IndexedArray<ShopItemVariation, HOUSE_FIRST_WEAPON_SHOP, HOUSE_LAST_WEAPON_SHOP> weaponShopVariationStandard = {{
    {HOUSE_WEAPON_SHOP_EMERALD_ISLAND,      { ITEM_TREASURE_LEVEL_1, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_BOW,    RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_HARMONDALE,          { ITEM_TREASURE_LEVEL_1, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_DAGGER, RANDOM_ITEM_MACE,   RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_ERATHIA,             { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_DAGGER, RANDOM_ITEM_AXE,    RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_TULAREAN_FOREST,     { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_BOW,     RANDOM_ITEM_BOW,    RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR } }},
    {HOUSE_WEAPON_SHOP_CELESTE,             { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_DAGGER,  RANDOM_ITEM_STAFF,  RANDOM_ITEM_AXE,    RANDOM_ITEM_BOW } }},
    {HOUSE_WEAPON_SHOP_PIT,                 { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_DAGGER,  RANDOM_ITEM_STAFF,  RANDOM_ITEM_AXE,    RANDOM_ITEM_BOW } }},
    {HOUSE_WEAPON_SHOP_MOUNT_NIGHON,        { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_STAFF,   RANDOM_ITEM_DAGGER, RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_TATALIA_1,           { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_WEAPON,  RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_AVLEE,               { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_BOW,     RANDOM_ITEM_BOW,    RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR } }},
    {HOUSE_WEAPON_SHOP_STONE_CITY,          { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_MACE,    RANDOM_ITEM_MACE,   RANDOM_ITEM_AXE,    RANDOM_ITEM_AXE } }},
    {HOUSE_WEAPON_SHOP_CASTLE_HARMONDALE,   { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_SWORD,  RANDOM_ITEM_DAGGER, RANDOM_ITEM_DAGGER } }},
    {HOUSE_WEAPON_SHOP_TATALIA_2,           { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_SWORD,  RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR } }},
    {HOUSE_13,                              { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_STAFF,   RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR } }},
    {HOUSE_14,                              { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_MACE,    RANDOM_ITEM_AXE,    RANDOM_ITEM_MACE,   RANDOM_ITEM_CLUB } }}
}};

static constexpr IndexedArray<ShopItemVariation, HOUSE_FIRST_WEAPON_SHOP, HOUSE_LAST_WEAPON_SHOP> weaponShopVariationSpecial = {{
    {HOUSE_WEAPON_SHOP_EMERALD_ISLAND,      { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_AXE,     RANDOM_ITEM_STAFF,  RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_HARMONDALE,          { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_DAGGER, RANDOM_ITEM_MACE,   RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_ERATHIA,             { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_DAGGER, RANDOM_ITEM_AXE,    RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_TULAREAN_FOREST,     { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_BOW,     RANDOM_ITEM_BOW,    RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR } }},
    {HOUSE_WEAPON_SHOP_CELESTE,             { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_SPEAR,  RANDOM_ITEM_MACE,   RANDOM_ITEM_BOW } }},
    {HOUSE_WEAPON_SHOP_PIT,                 { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_SPEAR,  RANDOM_ITEM_MACE,   RANDOM_ITEM_BOW } }},
    {HOUSE_WEAPON_SHOP_MOUNT_NIGHON,        { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_STAFF,   RANDOM_ITEM_DAGGER, RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_TATALIA_1,           { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_WEAPON,  RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON, RANDOM_ITEM_WEAPON } }},
    {HOUSE_WEAPON_SHOP_AVLEE,               { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_BOW,     RANDOM_ITEM_BOW,    RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR } }},
    {HOUSE_WEAPON_SHOP_STONE_CITY,          { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_MACE,    RANDOM_ITEM_MACE,   RANDOM_ITEM_AXE,    RANDOM_ITEM_AXE } }},
    {HOUSE_WEAPON_SHOP_CASTLE_HARMONDALE,   { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_SWORD,   RANDOM_ITEM_SWORD,  RANDOM_ITEM_DAGGER, RANDOM_ITEM_DAGGER } }},
    {HOUSE_WEAPON_SHOP_TATALIA_2,           { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_DAGGER,  RANDOM_ITEM_DAGGER, RANDOM_ITEM_BOW,    RANDOM_ITEM_WEAPON } }},
    {HOUSE_13,                              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_STAFF,   RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR,  RANDOM_ITEM_SPEAR } }},
    {HOUSE_14,                              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_MACE,    RANDOM_ITEM_AXE,    RANDOM_ITEM_MACE,   RANDOM_ITEM_CLUB } }}
}};

Pointi WeaponShopScreen::shelfPosition(int slot) const {
    return {60 - shop_ui_items_in_store[slot]->width() / 2 + 70 * slot, weaponYPos[slot] + 30};
}

void WeaponShopScreen::generateShopItems(bool isSpecial) {
    std::array<Item, 12> &itemArray = isSpecial ? pParty->specialItemsInShops[houseId()] : pParty->standartItemsInShops[houseId()];
    const ShopItemVariation variation = isSpecial ? weaponShopVariationSpecial[houseId()] : weaponShopVariationStandard[houseId()];

    for (int i = 0; i < itemAmountInShop[buildingType()]; i++) {
        RandomItemType itemClass = variation.itemClass[grng->random(4)];
        pItemTable->generateItem(variation.treasureLevel, itemClass, &itemArray[i]);
        itemArray[i].SetIdentified();
    }

    pParty->InTheShopFlags[houseId()] = 0;
}

std::vector<DialogueId> WeaponShopScreen::listShopLearnableSkills() {
    std::vector<RandomItemType> itemClasses;
    std::vector<DialogueId> skillsOptions;

    addUniqueItemClasses(weaponShopVariationStandard[houseId()], itemClasses);
    addUniqueItemClasses(weaponShopVariationSpecial[houseId()], itemClasses);

    for (RandomItemType itemClass : itemClasses) {
        DialogueId dialogue = getSkillLearnDialogueForItemClass(itemClass);
        if (dialogue != DIALOGUE_NULL)
            skillsOptions.push_back(dialogue);
    }

    return skillsOptions;
}
