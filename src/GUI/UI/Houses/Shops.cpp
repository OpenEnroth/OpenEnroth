#include "Shops.h"

#include <algorithm>
#include <string>
#include <array>
#include <vector>
#include <memory>

#include "Engine/Engine.h"
#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Localization.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/MerchantTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Data/AwardEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/ItemGrid.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/Popups/ItemPopup.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/IndexedArray.h"

struct ITEM_VARIATION {
    ItemTreasureLevel treasureLevel;
    std::array<RandomItemType, 4> itemClass;
};

static constexpr IndexedArray<ITEM_VARIATION, HOUSE_FIRST_WEAPON_SHOP, HOUSE_LAST_WEAPON_SHOP> weaponShopVariationStandard = {{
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

static constexpr IndexedArray<ITEM_VARIATION, HOUSE_FIRST_WEAPON_SHOP, HOUSE_LAST_WEAPON_SHOP> weaponShopVariationSpecial = {{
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

static constexpr IndexedArray<ITEM_VARIATION, HOUSE_FIRST_ARMOR_SHOP, HOUSE_LAST_ARMOR_SHOP> armorShopTopRowVariationStandard = {{
    {HOUSE_ARMOR_SHOP_EMERALD_ISLAND,       { ITEM_TREASURE_LEVEL_1, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_HARMONDALE,           { ITEM_TREASURE_LEVEL_1, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_ERATHIA,              { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_TULAREAN_FOREST,      { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_CELESTE,              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_PIT,                  { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_MOUNT_NIGHON,         { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_TATALIA_1,            { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_AVLEE,                { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_STONE_CITY,           { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_CASTLE_HARMONDALE,    { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_TATALIA_2,            { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_27,                              { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_28,                              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET,  RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }}
}};

static constexpr IndexedArray<ITEM_VARIATION, HOUSE_FIRST_ARMOR_SHOP, HOUSE_LAST_ARMOR_SHOP> armorShopBottomRowVariationStandard = {{
    {HOUSE_ARMOR_SHOP_EMERALD_ISLAND,       { ITEM_TREASURE_LEVEL_1, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_HARMONDALE,           { ITEM_TREASURE_LEVEL_1, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_ERATHIA,              { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR } }},
    {HOUSE_ARMOR_SHOP_TULAREAN_FOREST,      { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR } }},
    {HOUSE_ARMOR_SHOP_CELESTE,              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_PIT,                  { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_MOUNT_NIGHON,         { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR } }},
    {HOUSE_ARMOR_SHOP_TATALIA_1,            { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_SHIELD,         RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_AVLEE,                { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR } }},
    {HOUSE_ARMOR_SHOP_STONE_CITY,           { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_CHAIN_ARMOR,     RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR } }},
    {HOUSE_ARMOR_SHOP_CASTLE_HARMONDALE,    { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR } }},
    {HOUSE_ARMOR_SHOP_TATALIA_2,            { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_PLATE_ARMOR,     RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_27,                              { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_PLATE_ARMOR,     RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_28,                              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_PLATE_ARMOR,     RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_SHIELD } }}
}};

static constexpr IndexedArray<ITEM_VARIATION, HOUSE_FIRST_ARMOR_SHOP, HOUSE_LAST_ARMOR_SHOP> armorShopTopRowVariationSpecial = {{
    {HOUSE_ARMOR_SHOP_EMERALD_ISLAND,       { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_HARMONDALE,           { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_ERATHIA,              { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_TULAREAN_FOREST,      { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_CELESTE,              { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_PIT,                  { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_MOUNT_NIGHON,         { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_TATALIA_1,            { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_AVLEE,                { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_STONE_CITY,           { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_CASTLE_HARMONDALE,    { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_ARMOR_SHOP_TATALIA_2,            { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_27,                              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }},
    {HOUSE_28,                              { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_HELMET, RANDOM_ITEM_HELMET, RANDOM_ITEM_GAUNTLETS, RANDOM_ITEM_GAUNTLETS } }}
}};

static constexpr IndexedArray<ITEM_VARIATION, HOUSE_FIRST_ARMOR_SHOP, HOUSE_LAST_ARMOR_SHOP> armorShopBottomRowVariationSpecial = {{
    {HOUSE_ARMOR_SHOP_EMERALD_ISLAND,       { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_HARMONDALE,           { ITEM_TREASURE_LEVEL_2, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_ERATHIA,              { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR } }},
    {HOUSE_ARMOR_SHOP_TULAREAN_FOREST,      { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR} }},
    {HOUSE_ARMOR_SHOP_CELESTE,              { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_PIT,                  { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_MOUNT_NIGHON,         { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR } }},
    {HOUSE_ARMOR_SHOP_TATALIA_1,            { ITEM_TREASURE_LEVEL_3, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_SHIELD,         RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_AVLEE,                { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR } }},
    {HOUSE_ARMOR_SHOP_STONE_CITY,           { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_CHAIN_ARMOR,     RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_PLATE_ARMOR,    RANDOM_ITEM_SHIELD } }},
    {HOUSE_ARMOR_SHOP_CASTLE_HARMONDALE,    { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_LEATHER_ARMOR,   RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_LEATHER_ARMOR,  RANDOM_ITEM_CHAIN_ARMOR} }},
    {HOUSE_ARMOR_SHOP_TATALIA_2,            { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_CHAIN_ARMOR,     RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR,    RANDOM_ITEM_CHAIN_ARMOR} }},
    {HOUSE_27,                              { ITEM_TREASURE_LEVEL_4, { RANDOM_ITEM_SHIELD,          RANDOM_ITEM_SHIELD,         RANDOM_ITEM_SHIELD,         RANDOM_ITEM_SHIELD } }},
    {HOUSE_28,                              { ITEM_TREASURE_LEVEL_5, { RANDOM_ITEM_PLATE_ARMOR,     RANDOM_ITEM_PLATE_ARMOR,    RANDOM_ITEM_PLATE_ARMOR,    RANDOM_ITEM_PLATE_ARMOR } }}
}};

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

static constexpr IndexedArray<ItemTreasureLevel, HOUSE_FIRST_ALCHEMY_SHOP, HOUSE_LAST_ALCHEMY_SHOP> alchemyShopVariationStandard = {{
    {HOUSE_ALCHEMY_SHOP_EMERALD_ISLAND,     ITEM_TREASURE_LEVEL_1},
    {HOUSE_ALCHEMY_SHOP_HARMONDALE,         ITEM_TREASURE_LEVEL_1},
    {HOUSE_ALCHEMY_SHOP_ERATHIA,            ITEM_TREASURE_LEVEL_2},
    {HOUSE_ALCHEMY_SHOP_TULAREAN_FOREST,    ITEM_TREASURE_LEVEL_2},
    {HOUSE_ALCHEMY_SHOP_DEYJA,              ITEM_TREASURE_LEVEL_3},
    {HOUSE_ALCHEMY_SHOP_BRACADA_DESERT,     ITEM_TREASURE_LEVEL_3},
    {HOUSE_ALCHEMY_SHOP_CELESTE,            ITEM_TREASURE_LEVEL_4},
    {HOUSE_ALCHEMY_SHOP_PIT,                ITEM_TREASURE_LEVEL_4},
    {HOUSE_ALCHEMY_SHOP_STONE_CITY,         ITEM_TREASURE_LEVEL_2},
    {HOUSE_ALCHEMY_SHOP_CASTLE_HARMONDALE,  ITEM_TREASURE_LEVEL_2},
    {HOUSE_52,                              ITEM_TREASURE_LEVEL_2},
    {HOUSE_53,                              ITEM_TREASURE_LEVEL_2}
}};

static constexpr IndexedArray<ItemTreasureLevel, HOUSE_FIRST_ALCHEMY_SHOP, HOUSE_LAST_ALCHEMY_SHOP> alchemyShopVariationSpecial = {{
    {HOUSE_ALCHEMY_SHOP_EMERALD_ISLAND,     ITEM_TREASURE_LEVEL_2},
    {HOUSE_ALCHEMY_SHOP_HARMONDALE,         ITEM_TREASURE_LEVEL_2},
    {HOUSE_ALCHEMY_SHOP_ERATHIA,            ITEM_TREASURE_LEVEL_3},
    {HOUSE_ALCHEMY_SHOP_TULAREAN_FOREST,    ITEM_TREASURE_LEVEL_3},
    {HOUSE_ALCHEMY_SHOP_DEYJA,              ITEM_TREASURE_LEVEL_4},
    {HOUSE_ALCHEMY_SHOP_BRACADA_DESERT,     ITEM_TREASURE_LEVEL_4},
    {HOUSE_ALCHEMY_SHOP_CELESTE,            ITEM_TREASURE_LEVEL_5},
    {HOUSE_ALCHEMY_SHOP_PIT,                ITEM_TREASURE_LEVEL_5},
    {HOUSE_ALCHEMY_SHOP_STONE_CITY,         ITEM_TREASURE_LEVEL_3},
    {HOUSE_ALCHEMY_SHOP_CASTLE_HARMONDALE,  ITEM_TREASURE_LEVEL_2},
    {HOUSE_52,                              ITEM_TREASURE_LEVEL_2},
    {HOUSE_53,                              ITEM_TREASURE_LEVEL_2}
}};

std::array<std::shared_ptr<GraphicsImage>, 12> shop_ui_items_in_store;
std::array<int, 6> weaponYPos;

bool isStealingModeActive() {
    return keyboardInputHandler->IsStealingToggled() && pParty->activeCharacter().CanSteal();
}

void addUniqueItemClasses(const ITEM_VARIATION &variation, std::vector<RandomItemType> &set) {
    for (RandomItemType itemClass : variation.itemClass)
        if (std::find(set.begin(), set.end(), itemClass) == set.end())
            set.push_back(itemClass);
}

DialogueId getSkillLearnDualogueForItemClass(RandomItemType itemClass) {
    switch (itemClass) {
      case RANDOM_ITEM_SWORD:
        return DIALOGUE_LEARN_SWORD;
      case RANDOM_ITEM_DAGGER:
        return DIALOGUE_LEARN_DAGGER;
      case RANDOM_ITEM_AXE:
        return DIALOGUE_LEARN_AXE;
      case RANDOM_ITEM_SPEAR:
        return DIALOGUE_LEARN_SPEAR;
      case RANDOM_ITEM_BOW:
        return DIALOGUE_LEARN_BOW;
      case RANDOM_ITEM_MACE:
        return DIALOGUE_LEARN_MACE;
      case RANDOM_ITEM_STAFF:
        return DIALOGUE_LEARN_STAFF;
      case RANDOM_ITEM_LEATHER_ARMOR:
        return DIALOGUE_LEARN_LEATHER;
      case RANDOM_ITEM_CHAIN_ARMOR:
        return DIALOGUE_LEARN_CHAIN;
      case RANDOM_ITEM_PLATE_ARMOR:
        return DIALOGUE_LEARN_PLATE;
      case RANDOM_ITEM_SHIELD:
        return DIALOGUE_LEARN_SHIELD;
      default:
        return DIALOGUE_NULL;
    }
}

GUIWindow_Shop::GUIWindow_Shop(HouseId houseId) : GUIWindow_House(houseId), _shelves(_shopBackground), _inventory("House_Inventory") {
    _inventory.grid()->clicked().connect(this, &GUIWindow_Shop::houseScreenClick);
    _shelves.setVisible(false);
    _inventory.setVisible(false);
    scene()->addChild(&_shelves, {0, 0});
    scene()->addChild(&_inventory, {0, 0});
    _throwOutTimer.timeout().connect(this, &GUIWindow_Shop::goBack);
}

GUIWindow_Shop::~GUIWindow_Shop() = default;

TopicResult GUIWindow_Shop::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_SHOP_BUY_STANDARD || option == DIALOGUE_SHOP_BUY_SPECIAL) {
        if (pParty->PartyTimes.shopNextRefreshTime[houseId()] < pParty->GetPlayingTime()) {
            generateShopItems(false);
            generateShopItems(true);
            Time nextGenTime = pParty->GetPlayingTime() + Duration::fromDays(houseTable[houseId()].generation_interval_days);
            pParty->PartyTimes.shopNextRefreshTime[houseId()] = nextGenTime;
        }

        HouseType shopType = buildingType();
        const std::array<Item, 12> &itemArray = (option == DIALOGUE_SHOP_BUY_STANDARD) ? pParty->standartItemsInShops[houseId()] : pParty->specialItemsInShops[houseId()];
        for (int i = 0; i < itemAmountInShop[shopType]; ++i)
            if (itemArray[i].itemId != ITEM_NULL)
                shop_ui_items_in_store[i] = assets->getIcon(itemArray[i].GetIconName());
        if (shopType == HOUSE_TYPE_WEAPON_SHOP) {
            // Note that we're using grng here for a reason - we want recorded mouse clicks to work.
            for (int i = 0; i < itemAmountInShop[shopType]; ++i)
                if (itemArray[i].itemId != ITEM_NULL)
                    weaponYPos[i] = grng->random(300 - (shop_ui_items_in_store[i]->height()));
        }
    } else if (option == DIALOGUE_SHOP_SELL || option == DIALOGUE_SHOP_IDENTIFY || option == DIALOGUE_SHOP_REPAIR) {
        pParty->placeHeldItemInInventoryOrDrop();
    }
    return GUIWindow_House::houseDialogueOptionSelected(option);
}

void GUIWindow_Shop::buildPage(HousePage *page) {
    switch (page->dialogue()) {
      case DIALOGUE_MAIN:
        if (listShopLearnableSkills().empty()) { // Vanilla MM7 always offers "Learn Skills", even in Vander's Blades & Bows in Tatalia, which has nothing to teach.
            addTopics(page, {DIALOGUE_SHOP_BUY_STANDARD, DIALOGUE_SHOP_BUY_SPECIAL, DIALOGUE_SHOP_DISPLAY_EQUIPMENT}, colorTable.Sunflower);
        } else {
            addTopics(page, {DIALOGUE_SHOP_BUY_STANDARD, DIALOGUE_SHOP_BUY_SPECIAL, DIALOGUE_SHOP_DISPLAY_EQUIPMENT, DIALOGUE_LEARN_SKILLS}, colorTable.Sunflower);
        }
        break;
      case DIALOGUE_SHOP_DISPLAY_EQUIPMENT:
        addTopics(page, listItemServices(), colorTable.Sunflower);
        break;
      case DIALOGUE_LEARN_SKILLS:
        addSkills(page, listShopLearnableSkills(), colorTable.Sunflower);
        break;
      default:
        GUIWindow_House::buildPage(page);
        break;
    }
}

void GUIWindow_Shop::houseScreenClick() {
    if (!canCharacterAct()) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    switch (currentDialogue()) {
        case DIALOGUE_SHOP_DISPLAY_EQUIPMENT: {
            setCharacterScreenPage(CHARACTER_PAGE_INVENTORY); // The equipment view counts as the character screen's inventory page.
            pParty->activeCharacter().OnInventoryLeftClick(_inventory.mousePoint());
            break;
        }

        case DIALOGUE_SHOP_SELL: {
            InventoryEntry entry = inventoryEntryUnderMouse();
            if (!entry)
                return;

            if (entry->canSellRepairIdentifyAt(houseId())) {
                _transactionPerformed = true;
                pParty->activeCharacter().SalesProcess(entry, houseId());
                pParty->activeCharacter().playReaction(SPEECH_ITEM_SOLD);
                return;
            }

            pParty->activeCharacter().playReaction(SPEECH_WRONG_SHOP);
            pAudioPlayer->playUISound(SOUND_error);
            break;
        }

        case DIALOGUE_SHOP_IDENTIFY: {
            InventoryEntry entry = inventoryEntryUnderMouse();
            if (!entry)
                return;

            float fPriceMultiplier = houseTable[houseId()].fPriceMultiplier;
            int uPriceItemService = PriceCalculator::itemIdentificationPriceForPlayer(&pParty->activeCharacter(), fPriceMultiplier);
            Item &item = *entry;

            if (!(item.flags & ITEM_IDENTIFIED)) {
                if (item.canSellRepairIdentifyAt(houseId())) {
                    if (pParty->GetGold() >= uPriceItemService) {
                        _transactionPerformed = true;
                        pParty->TakeGold(uPriceItemService);
                        item.flags |= ITEM_IDENTIFIED;
                        pParty->activeCharacter().playReaction(SPEECH_SHOP_IDENTIFY);
                        engine->_statusBar->setEvent(LSTR_DONE);
                        return;
                    }

                    playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
                    engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
                    return;
                }

                pAudioPlayer->playUISound(SOUND_error);
                pParty->activeCharacter().playReaction(SPEECH_WRONG_SHOP);
                return;
            }

            pParty->activeCharacter().playReaction(SPEECH_ALREADY_INDENTIFIED);
            break;
        }

        case DIALOGUE_SHOP_REPAIR: {
            InventoryEntry entry = inventoryEntryUnderMouse();
            if (!entry)
                return;

            Item &item = *entry;
            float fPriceMultiplier = houseTable[houseId()].fPriceMultiplier;
            int uPriceItemService = PriceCalculator::itemRepairPriceForPlayer(&pParty->activeCharacter(), item.GetValue(), fPriceMultiplier);

            if (item.flags & ITEM_BROKEN) {
                if (item.canSellRepairIdentifyAt(houseId())) {
                    if (pParty->GetGold() >= uPriceItemService) {
                        _transactionPerformed = true;
                        pParty->TakeGold(uPriceItemService);
                        item.flags = (item.flags & ~ITEM_BROKEN) | ITEM_IDENTIFIED;
                        pParty->activeCharacter().playReaction(SPEECH_SHOP_REPAIR);
                        engine->_statusBar->setEvent(LSTR_GOOD_AS_NEW);
                        return;
                    }

                    playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
                    engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
                    return;
                }

                pAudioPlayer->playUISound(SOUND_error);
                pParty->activeCharacter().playReaction(SPEECH_WRONG_SHOP);
                return;
            }

            pParty->activeCharacter().playReaction(SPEECH_ALREADY_INDENTIFIED);
            break;
        }

        case DIALOGUE_SHOP_BUY_STANDARD:
        case DIALOGUE_SHOP_BUY_SPECIAL: {
            int slot = _shelves.itemAt(mouse->position());
            if (slot < 0)
                return;
            Item *boughtItem = shopItem(slot);
            if (boughtItem->itemId == ITEM_NULL)
                return; // Bought since the last frame.

            float fPriceMultiplier = houseTable[houseId()].fPriceMultiplier;
            int uPriceItemService = PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), boughtItem->GetValue(), fPriceMultiplier);
            int stealResult = 0;
            int stealDifficulty = 0;
            int fine;
            if (engine->_currentLoadedMapId != MAP_INVALID)
                stealDifficulty = pMapTable->pInfos[engine->_currentLoadedMapId].baseStealingFine;
            int partyReputation = pParty->GetPartyReputation();
            if (isStealingModeActive()) {
                stealResult = pParty->activeCharacter().StealFromShop(boughtItem, stealDifficulty, partyReputation, 0, &fine);
                if (!stealResult) {
                    // caught stealing no item
                    processStealingResult(0, fine);
                    return;
                }
            } else if (pParty->GetGold() < uPriceItemService) {
                playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
                engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
                return;
            }

            if (std::optional<Pointi> gridPos = pParty->activeCharacter().inventory.findSpace(*boughtItem)) {
                boughtItem->SetIdentified();
                InventoryEntry entry = pParty->activeCharacter().inventory.add(*gridPos, *boughtItem);
                if (stealResult != 0) {  // stolen
                    entry->SetStolen();
                    processStealingResult(stealResult, fine);
                } else {
                    _transactionPerformed = true;
                    pParty->TakeGold(uPriceItemService);
                }
                boughtItem->Reset();
                pParty->activeCharacter().playReaction(SPEECH_ITEM_BUY);
                return;
            } else {
                pParty->activeCharacter().playReaction(SPEECH_NO_ROOM);
                engine->_statusBar->setEvent(LSTR_PACK_IS_FULL);
                return;
            }
            break;
        }

        default:
            // Do nothing
            break;
    }
}

void GUIWindow_Shop::playHouseGoodbyeSpeech() {
    bool rudeReaction = true;

    if (pParty->PartyTimes.shopBanTimes[houseId()] <= pParty->GetPlayingTime()) {
        if (pParty->GetGold() <= 10000) {
            if (_transactionPerformed)
                playHouseSound(houseId(), HOUSE_SOUND_SHOP_GOODBYE_POLITE);
            return;
        }
        playHouseSound(houseId(), _transactionPerformed ? HOUSE_SOUND_SHOP_GOODBYE_POLITE : HOUSE_SOUND_SHOP_GOODBYE_RUDE);
        rudeReaction = !_transactionPerformed;
    }
    if (rudeReaction && !pParty->_delayedReactionTimer) {
        int id = pParty->getRandomActiveCharacterId(vrng);

        if (id != -1) {
            pParty->setDelayedReaction(SPEECH_SHOP_RUDE, id);
            return;
        }
    }
}

std::optional<PopupSubject> GUIWindow_Shop::popupSubjectAt(Pointi point) {
    int slot = _shelves.itemAt(point);
    return slot >= 0 ? itemSubject(shopItem(slot)) : std::nullopt;
}

void GUIWindow_Shop::processStealingResult(int stealingResult, int fineToAdd) {  // not working properly??
    int reputationDelta = 0;

    if (stealingResult == 0 || stealingResult == 1) {  // got caught
        pParty->uFine = std::clamp(pParty->uFine + fineToAdd, 0, 4000000);
        if (pParty->uFine)
            for (Character &player : pParty->pCharacters)
                if (!player._achievedAwardsBits[AWARD_FINE])
                    player._achievedAwardsBits.set(AWARD_FINE);
        if (stealingResult == 1) {
            reputationDelta = 2;
        } else {
            reputationDelta = 1;
        }

        // only ban when caught
        pParty->PartyTimes.shopBanTimes[houseId()] = pParty->GetPlayingTime() + Duration::fromDays(1);
        _throwOutTimer.start(Duration(), Duration()); // Goes back a level a frame, until the party is out of the shop.
    } else {
        reputationDelta = 2;
    }

    pParty->InTheShopFlags[houseId()] = 1;

    LocationInfo &loc = currentLocationInfo();
    loc.reputation += reputationDelta;
    if (loc.reputation > 10000)
        loc.reputation = 10000;
}

std::optional<HouseNotice> GUIWindow_Shop::proprietorNotice(const HousePage &page) const {
    if (page.dialogue() == DIALOGUE_SHOP_DISPLAY_EQUIPMENT)
        return std::nullopt;
    if (std::optional<HouseNotice> result = GUIWindow_House::proprietorNotice(page))
        return result;

    switch (page.dialogue()) {
      case DIALOGUE_SHOP_BUY_STANDARD:
      case DIALOGUE_SHOP_BUY_SPECIAL:
        return waresNotice();
      case DIALOGUE_SHOP_SELL:
      case DIALOGUE_SHOP_IDENTIFY:
      case DIALOGUE_SHOP_REPAIR:
        return serviceNotice();
      default:
        return std::nullopt;
    }
}

std::optional<std::string> GUIWindow_Shop::proprietorTopicText(DialogueId topic) const {
    switch (topic) {
      case DIALOGUE_SHOP_BUY_STANDARD:
        return localization->str(LSTR_STANDARD);
      case DIALOGUE_SHOP_BUY_SPECIAL:
        return localization->str(LSTR_SPECIAL);
      case DIALOGUE_SHOP_DISPLAY_EQUIPMENT:
        return localization->str(LSTR_DISPLAY_INVENTORY);
      case DIALOGUE_SHOP_SELL:
        return localization->str(LSTR_SELL);
      case DIALOGUE_SHOP_IDENTIFY:
        return localization->str(LSTR_IDENTIFY);
      case DIALOGUE_SHOP_REPAIR:
        return localization->str(LSTR_REPAIR);
      default:
        return GUIWindow_House::proprietorTopicText(topic);
    }
}

/**
 * @param topic                         Topic that shows the shop's wares or the active character's items.
 * @return                              What the status bar asks for on the topic's page, or none.
 */
static std::optional<LstrId> promptForTopic(DialogueId topic) {
    switch (topic) {
      case DIALOGUE_SHOP_BUY_STANDARD:
      case DIALOGUE_SHOP_BUY_SPECIAL:
        return isStealingModeActive() ? LSTR_STEAL_ITEM : LSTR_SELECT_THE_ITEM_TO_BUY;
      case DIALOGUE_SHOP_SELL:
        return LSTR_SELECT_THE_ITEM_TO_SELL;
      case DIALOGUE_SHOP_IDENTIFY:
        return LSTR_SELECT_THE_ITEM_TO_IDENTIFY;
      case DIALOGUE_SHOP_REPAIR:
        return LSTR_SELECT_THE_ITEM_TO_REPAIR;
      default:
        return std::nullopt;
    }
}

void GUIWindow_Shop::updateWidgets() {
    DialogueId dialogue = gui()->isLive(page()) ? currentDialogue() : DIALOGUE_NULL; // The character screen can be over the wares.
    _shelves.setVisible(dialogue == DIALOGUE_SHOP_BUY_STANDARD || dialogue == DIALOGUE_SHOP_BUY_SPECIAL);
    if (_shelves.isVisible()) {
        for (int slot = 0; slot < itemAmountInShop[buildingType()]; slot++) {
            bool isSold = shopItem(slot)->itemId == ITEM_NULL;
            _shelves.setItem(slot, isSold ? nullptr : shop_ui_items_in_store[slot], isSold ? Pointi() : shelfPosition(slot));
        }
    }

    bool showsInventory = pParty->hasActiveCharacter() && // Nobody is after the last one has drunk a potion.
                          (dialogue == DIALOGUE_SHOP_DISPLAY_EQUIPMENT || dialogue == DIALOGUE_SHOP_SELL ||
                           dialogue == DIALOGUE_SHOP_IDENTIFY || dialogue == DIALOGUE_SHOP_REPAIR);
    _inventory.setVisible(showsInventory);
    if (showsInventory) {
        _inventory.setInventory(&pParty->activeCharacter().inventory);
        _inventory.setTrimmed(viewFrameFits(viewPanel()->frameStyle(), InventoryView::TRIMMED_SIZE, gameScreen()->viewSlot()));
    }
    setCoveringScene(showsInventory ? std::optional(_inventory.artSize()) : std::nullopt);
    GUIWindow_House::updateWidgets();
}

std::optional<std::string> GUIWindow_Shop::statusPrompt() const {
    std::optional<LstrId> prompt = canCharacterAct() ? promptForTopic(currentDialogue()) : std::nullopt;
    return prompt ? std::optional<std::string>(localization->str(*prompt)) : std::nullopt;
}

Pointi GUIWindow_WeaponShop::shelfPosition(int slot) const {
    return {60 - shop_ui_items_in_store[slot]->width() / 2 + 70 * slot, weaponYPos[slot] + 30};
}

Pointi GUIWindow_ArmorShop::shelfPosition(int slot) const {
    GraphicsImage &image = *shop_ui_items_in_store[slot];
    if (slot >= 4)
        return {90 - image.width() / 2 + 105 * slot - 420, 126};
    return {86 - image.width() / 2 + 105 * slot, 98 - image.height()};
}

Pointi GUIWindow_MagicAlchemyShop::shelfPosition(int slot) const {
    GraphicsImage &image = *shop_ui_items_in_store[slot];
    Pointi result;
    if (slot >= 6) {
        result = {75 * slot - image.width() / 2 + 40 - 450, std::max(0, 308 - image.height())};
    } else {
        result = {75 * slot - image.width() / 2 + 40, std::max(0, 152 - image.height())};
    }
    if ((slot == 0 || slot == 6) && result.x < 18)
        result.x = 18;
    if ((slot == 5 || slot == 11) && result.x > 457 - image.width())
        result.x = 457 - image.width();
    return result;
}

void GUIWindow_WeaponShop::generateShopItems(bool isSpecial) {
    std::array<Item, 12> &itemArray = isSpecial ? pParty->specialItemsInShops[houseId()] : pParty->standartItemsInShops[houseId()];
    const ITEM_VARIATION variation = isSpecial ? weaponShopVariationSpecial[houseId()] : weaponShopVariationStandard[houseId()];

    for (int i = 0; i < itemAmountInShop[buildingType()]; i++) {
        RandomItemType itemClass = variation.itemClass[grng->random(4)];
        pItemTable->generateItem(variation.treasureLevel, itemClass, &itemArray[i]);
        itemArray[i].SetIdentified();
    }

    pParty->InTheShopFlags[houseId()] = 0;
}

void GUIWindow_ArmorShop::generateShopItems(bool isSpecial) {
    std::array<Item, 12> &itemArray = isSpecial ? pParty->specialItemsInShops[houseId()] : pParty->standartItemsInShops[houseId()];
    const ITEM_VARIATION variationTop = isSpecial ? armorShopTopRowVariationSpecial[houseId()] : armorShopTopRowVariationStandard[houseId()];
    const ITEM_VARIATION variationBottom = isSpecial ? armorShopBottomRowVariationSpecial[houseId()] : armorShopBottomRowVariationStandard[houseId()];

    for (int i = 0; i < itemAmountInShop[buildingType()]; i++) {
        RandomItemType itemClass;
        ItemTreasureLevel treasureLvl;

        if (i >= 4) {
            treasureLvl = variationBottom.treasureLevel;
            itemClass = variationBottom.itemClass[grng->random(4)];
        } else {
            treasureLvl = variationTop.treasureLevel;
            itemClass = variationTop.itemClass[grng->random(4)];
        }
        pItemTable->generateItem(treasureLvl, itemClass, &itemArray[i]);
        itemArray[i].SetIdentified();
    }

    pParty->InTheShopFlags[houseId()] = 0;
}

void GUIWindow_MagicShop::generateShopItems(bool isSpecial) {
    std::array<Item, 12> &itemArray = isSpecial ? pParty->specialItemsInShops[houseId()] : pParty->standartItemsInShops[houseId()];
    ItemTreasureLevel treasureLvl = isSpecial ? magicShopVariationSpecial[houseId()] : magicShopVariationStandard[houseId()];

    for (int i = 0; i < itemAmountInShop[buildingType()]; i++) {
        pItemTable->generateItem(treasureLvl, RANDOM_ITEM_MICS, &itemArray[i]);
        itemArray[i].SetIdentified();
    }

    pParty->InTheShopFlags[houseId()] = 0;
}

void GUIWindow_AlchemyShop::generateShopItems(bool isSpecial) {
    std::array<Item, 12> &itemArray = isSpecial ? pParty->specialItemsInShops[houseId()] : pParty->standartItemsInShops[houseId()];
    ItemTreasureLevel treasureLvl = isSpecial ? alchemyShopVariationSpecial[houseId()] : alchemyShopVariationStandard[houseId()];
    RandomItemType bottomRowItemClass = isSpecial ? RANDOM_ITEM_POTION : RANDOM_ITEM_REAGENT;

    for (int i = 0; i < itemAmountInShop[buildingType()]; i++) {
        if (i < 6) {
            itemArray[i].Reset();
            if (isSpecial) {
                itemArray[i].itemId = grng->randomSample(allRecipeScrolls());
            } else {
                itemArray[i].itemId = ITEM_POTION_BOTTLE;
            }
        } else {
            pItemTable->generateItem(treasureLvl, bottomRowItemClass, &itemArray[i]);
            itemArray[i].SetIdentified();
        }
    }

    pParty->InTheShopFlags[houseId()] = 0;
}

std::vector<DialogueId> GUIWindow_WeaponShop::listShopLearnableSkills() {
    std::vector<RandomItemType> itemClasses;
    std::vector<DialogueId> skillsOptions;

    addUniqueItemClasses(weaponShopVariationStandard[houseId()], itemClasses);
    addUniqueItemClasses(weaponShopVariationSpecial[houseId()], itemClasses);

    for (RandomItemType itemClass : itemClasses) {
        DialogueId dialogue = getSkillLearnDualogueForItemClass(itemClass);
        if (dialogue != DIALOGUE_NULL)
            skillsOptions.push_back(dialogue);
    }

    return skillsOptions;
}

std::vector<DialogueId> GUIWindow_ArmorShop::listShopLearnableSkills() {
    std::vector<RandomItemType> itemClasses;
    std::vector<DialogueId> skillsOptions;

    addUniqueItemClasses(armorShopTopRowVariationStandard[houseId()], itemClasses);
    addUniqueItemClasses(armorShopBottomRowVariationStandard[houseId()], itemClasses);
    addUniqueItemClasses(armorShopTopRowVariationSpecial[houseId()], itemClasses);
    addUniqueItemClasses(armorShopBottomRowVariationSpecial[houseId()], itemClasses);

    for (RandomItemType itemClass : itemClasses) {
        DialogueId dialogue = getSkillLearnDualogueForItemClass(itemClass);
        if (dialogue != DIALOGUE_NULL)
            skillsOptions.push_back(dialogue);
    }

    return skillsOptions;
}

std::vector<DialogueId> GUIWindow_MagicShop::listShopLearnableSkills() {
    return {DIALOGUE_LEARN_ITEM_ID, DIALOGUE_LEARN_REPAIR};
}

std::vector<DialogueId> GUIWindow_AlchemyShop::listShopLearnableSkills() {
    return {DIALOGUE_LEARN_ALCHEMY, DIALOGUE_LEARN_MONSTER_ID};
}

std::optional<HouseNotice> GUIWindow_Shop::serviceNotice() const {
    InventoryEntry entry = inventoryEntryUnderMouse();
    if (!entry)
        return std::nullopt;

    Item *item = entry.get();
    auto say = [&](std::string_view phrase, ShopScreen screen) {
        return HouseNotice(BuildDialogueString(phrase, pParty->activeCharacterIndex(), houseNpcs[currentHouseNpc].npc, item, houseId(), screen), colorTable.White);
    };
    auto phraseFor = [&](ShopScreen screen) {
        return pParty->activeCharacter().SelectPhrasesTransaction(item, buildingType(), houseId(), screen);
    };
    switch (currentDialogue()) {
      case DIALOGUE_SHOP_SELL:
        return say(pMerchantsSellPhrases[phraseFor(SHOP_SCREEN_SELL)], SHOP_SCREEN_SELL);
      case DIALOGUE_SHOP_IDENTIFY:
        return say(item->IsIdentified() ? "%24" : pMerchantsIdentifyPhrases[phraseFor(SHOP_SCREEN_IDENTIFY)], SHOP_SCREEN_IDENTIFY);
      case DIALOGUE_SHOP_REPAIR:
        return item->flags & ITEM_BROKEN ? std::optional(say(pMerchantsRepairPhrases[phraseFor(SHOP_SCREEN_REPAIR)], SHOP_SCREEN_REPAIR)) : std::nullopt;
      default:
        return std::nullopt;
    }
}

std::optional<HouseNotice> GUIWindow_Shop::waresNotice() const {
    bool isSoldOut = true;
    for (int slot = 0; slot < itemAmountInShop[buildingType()]; slot++)
        isSoldOut = isSoldOut && shopItem(slot)->itemId == ITEM_NULL;
    if (isSoldOut) {
        Duration untilRestock = pParty->PartyTimes.shopNextRefreshTime[houseId()] - pParty->GetPlayingTime();
        return HouseNotice(localization->str(LSTR_PLEASE_TRY_BACK_IN) + MakeDateTimeString(untilRestock), colorTable.PaleCanary);
    }

    int slot = _shelves.itemAt(mouse->position());
    if (slot < 0)
        return std::nullopt;

    Item *item = shopItem(slot);
    std::string phrase = localization->str(LSTR_STEAL_24);
    if (!isStealingModeActive())
        phrase = pMerchantsBuyPhrases[pParty->activeCharacter().SelectPhrasesTransaction(item, buildingType(), houseId(), SHOP_SCREEN_BUY)];
    return HouseNotice(BuildDialogueString(phrase, pParty->activeCharacterIndex(), houseNpcs[currentHouseNpc].npc, item, houseId(), SHOP_SCREEN_BUY), colorTable.White);
}

// Alchemy shop is special. Instead of polite and rude goodbye dialogue it have
// polite and enthusiastic ones.
void GUIWindow_AlchemyShop::playHouseGoodbyeSpeech() {
    if (pParty->PartyTimes.shopBanTimes[houseId()] <= pParty->GetPlayingTime()) {
        playHouseSound(houseId(), _transactionPerformed ? HOUSE_SOUND_ALCHEMY_SHOP_GOODBYE_BOUGHT : HOUSE_SOUND_ALCHEMY_SHOP_GOODBYE_REGULAR);
    } else if (!pParty->_delayedReactionTimer) {
        int id = pParty->getRandomActiveCharacterId(vrng);

        if (id != -1)
            pParty->setDelayedReaction(SPEECH_SHOP_RUDE, id);
    }
}

InventoryEntry GUIWindow_Shop::inventoryEntryUnderMouse() const {
    return pParty->activeCharacter().inventory.entry(mapToInventoryGrid(_inventory.mousePoint(), Pointi(0, 0))); // Another character can be active since the last frame.
}

Item *GUIWindow_Shop::shopItem(int slot) const {
    return currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL ? &pParty->specialItemsInShops[houseId()][slot] : &pParty->standartItemsInShops[houseId()][slot];
}
