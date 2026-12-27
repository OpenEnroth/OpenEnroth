#include "WaresScreen.h"

#include <memory>
#include <optional>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Tables/HouseTable.h"

#include "GUI/ProgramGui.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Widgets/GameText.h"
#include "GUI/Widgets/StatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Color/ColorTable.h"

const IndexedArray<int, HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_DARK_GUILD> itemAmountInShop = {{
    {HOUSE_TYPE_WEAPON_SHOP,   6},
    {HOUSE_TYPE_ARMOR_SHOP,    8},
    {HOUSE_TYPE_MAGIC_SHOP,   12},
    {HOUSE_TYPE_ALCHEMY_SHOP, 12},
    {HOUSE_TYPE_FIRE_GUILD,   12},
    {HOUSE_TYPE_AIR_GUILD,    12},
    {HOUSE_TYPE_WATER_GUILD,  12},
    {HOUSE_TYPE_EARTH_GUILD,  12},
    {HOUSE_TYPE_SPIRIT_GUILD, 12},
    {HOUSE_TYPE_MIND_GUILD,   12},
    {HOUSE_TYPE_BODY_GUILD,   12},
    {HOUSE_TYPE_LIGHT_GUILD,  12},
    {HOUSE_TYPE_DARK_GUILD,   12}
}};

WaresScreen::WaresScreen(HouseId houseId) : HouseScreen(houseId), _shelves(buildingType()) {
    _shelves.itemClicked().connect(this, &WaresScreen::clickShelf);
    _shelves.setItemPopup([this](int slot) {
        Item *item = ware(slot);
        return item->itemId != ITEM_NULL ? warePopup(item) : std::nullopt; // It may be sold since the last frame.
    });
    _shelves.setVisible(false);
    scene()->addChild(&_shelves, {0, 0});
}

WaresScreen::~WaresScreen() = default;

void WaresScreen::updateWidgets() {
    _shelves.setVisible(gui()->isLive(page()) && isWaresTopic(currentDialogue())); // The character screen can be over the wares.
    if (_shelves.isVisible()) {
        for (int slot = 0; slot < itemAmountInShop[buildingType()]; slot++) {
            if (ware(slot)->itemId == ITEM_NULL) {
                _shelves.setItem(slot, nullptr, {});
                continue;
            }
            std::shared_ptr<GraphicsImage> image = assets->getIcon(ware(slot)->GetIconName());
            _shelves.setItem(slot, image, shelfPosition(slot, image->size()));
        }
    }
    HouseScreen::updateWidgets();
}

std::optional<HouseNotice> WaresScreen::proprietorNotice(const HousePageWidget &page) const {
    if (std::optional<HouseNotice> result = HouseScreen::proprietorNotice(page))
        return result;
    return isWaresTopic(page.dialogue()) ? waresNotice() : std::nullopt;
}

TopicResult WaresScreen::proprietorTopicSelected(DialogueId topic) {
    if (isWaresTopic(topic) && restockTime() < pParty->GetPlayingTime()) {
        restock();
        restockTime() = pParty->GetPlayingTime() + Duration::fromDays(houseTable[houseId()].generation_interval_days);
    }
    return HouseScreen::proprietorTopicSelected(topic);
}

void WaresScreen::wareClicked(Item *item) {
    float priceMultiplier = houseTable[houseId()].fPriceMultiplier;
    int price = PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), item->GetValue(), priceMultiplier);
    if (pParty->GetGold() < price) {
        playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
        return;
    }

    if (putIntoPack(item)) {
        _transactionPerformed = true;
        pParty->TakeGold(price);
        pParty->activeCharacter().playReaction(SPEECH_ITEM_BUY);
    }
}

InventoryEntry WaresScreen::putIntoPack(Item *item) {
    Character &character = pParty->activeCharacter();
    std::optional<Pointi> position = character.inventory.findSpace(*item);
    if (!position) {
        character.playReaction(SPEECH_NO_ROOM);
        engine->_statusBar->setEvent(LSTR_PACK_IS_FULL);
        return {};
    }

    item->SetIdentified();
    InventoryEntry result = character.inventory.add(*position, *item);
    item->Reset();
    return result;
}

void WaresScreen::clickShelf(int slot) {
    if (!canCharacterAct()) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    Item *item = ware(slot);
    if (item->itemId != ITEM_NULL) // It may be sold since the last frame.
        wareClicked(item);
}

std::optional<HouseNotice> WaresScreen::waresNotice() const {
    bool isSoldOut = true;
    for (int slot = 0; slot < itemAmountInShop[buildingType()]; slot++)
        isSoldOut = isSoldOut && ware(slot)->itemId == ITEM_NULL;
    if (isSoldOut) {
        Duration untilRestock = restockTime() - pParty->GetPlayingTime();
        return HouseNotice(localization->str(LSTR_PLEASE_TRY_BACK_IN) + MakeDateTimeString(untilRestock), colorTable.PaleCanary);
    }

    int slot = _shelves.hoveredItem();
    if (slot < 0)
        return std::nullopt;

    Item *item = ware(slot);
    return HouseNotice(BuildDialogueString(warePhrase(item), pParty->activeCharacterIndex(), houseNpcs[currentHouseNpc].npc, item, houseId(), SHOP_ACTION_BUY),
                       colorTable.White);
}
