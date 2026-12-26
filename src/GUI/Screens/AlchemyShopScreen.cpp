#include "AlchemyShopScreen.h"

#include <array>
#include <vector>

#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIDialogues.h"
#include "GUI/Widgets/ItemPopup.h"

#include "Utility/IndexedArray.h"

#include "HouseScreen.h"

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

void AlchemyShopScreen::generateShopItems(bool isSpecial) {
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

std::vector<DialogueId> AlchemyShopScreen::listShopLearnableSkills() {
    return {DIALOGUE_LEARN_ALCHEMY, DIALOGUE_LEARN_MONSTER_ID};
}

// Alchemy shop is special. Instead of polite and rude goodbye dialogue it have
// polite and enthusiastic ones.
void AlchemyShopScreen::playHouseGoodbyeSpeech() {
    if (pParty->PartyTimes.shopBanTimes[houseId()] <= pParty->GetPlayingTime()) {
        playHouseSound(houseId(), _transactionPerformed ? HOUSE_SOUND_ALCHEMY_SHOP_GOODBYE_BOUGHT : HOUSE_SOUND_ALCHEMY_SHOP_GOODBYE_REGULAR);
    } else if (!pParty->_delayedReactionTimer) {
        int id = pParty->getRandomActiveCharacterId(vrng);

        if (id != -1)
            pParty->setDelayedReaction(SPEECH_SHOP_RUDE, id);
    }
}
