#include "WeaponShopScreen.h"

#include <array>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Objects/Item.h"
#include "Engine/GUIDialogues.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"

#include "Utility/IndexedArray.h"

#include "ShopItemVariation.h"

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

TopicResult WeaponShopScreen::proprietorTopicSelected(DialogueId topic) {
    TopicResult result = ShopScreen::proprietorTopicSelected(topic);
    if (isWaresTopic(topic)) {
        // Note that we're using grng here for a reason - we want recorded mouse clicks to work.
        for (int slot = 0; slot < _itemY.size(); slot++)
            if (ware(slot)->itemId != ITEM_NULL)
                _itemY[slot] = grng->random(300 - assets->getIcon(ware(slot)->GetIconName())->height());
    }
    return result;
}

Pointi WeaponShopScreen::shelfPosition(int slot, Sizei size) const {
    return {60 - size.w / 2 + 70 * slot, _itemY[slot] + 30};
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
    return learnableSkillTopics({weaponShopVariationStandard[houseId()], weaponShopVariationSpecial[houseId()]});
}
