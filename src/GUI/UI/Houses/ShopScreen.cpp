#include "ShopScreen.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/MerchantTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/Character/CharacterScreen.h"
#include "GUI/UI/Character/ItemGrid.h"
#include "GUI/UI/GameScreen/GameScreen.h"
#include "GUI/UI/GameScreen/StatusBar.h"
#include "GUI/UI/Popups/ItemPopup.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Color/ColorTable.h"

#include "Utility/IndexedArray.h"

#include "HouseScreen.h"

std::array<std::shared_ptr<GraphicsImage>, 12> shop_ui_items_in_store;
std::array<int, 6> weaponYPos;

bool isStealingModeActive() {
    return keyboardInputHandler->IsStealingToggled() && pParty->activeCharacter().CanSteal();
}

ShopScreen::ShopScreen(HouseId houseId) : HouseScreen(houseId), _shelves(_shopBackground), _inventory("House_Inventory") {
    _inventory.grid()->clicked().connect(this, &ShopScreen::houseScreenClick);
    _shelves.setVisible(false);
    _inventory.setVisible(false);
    scene()->addChild(&_shelves, {0, 0});
    scene()->addChild(&_inventory, {0, 0});
    _throwOutTimer.timeout().connect(this, &ShopScreen::goBack);
}

ShopScreen::~ShopScreen() = default;

TopicResult ShopScreen::houseDialogueOptionSelected(DialogueId option) {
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
    return HouseScreen::houseDialogueOptionSelected(option);
}

void ShopScreen::buildPage(HousePageWidget *page) {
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
        HouseScreen::buildPage(page);
        break;
    }
}

void ShopScreen::houseScreenClick() {
    if (!canCharacterAct()) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    switch (currentDialogue()) {
        case DIALOGUE_SHOP_DISPLAY_EQUIPMENT: {
            setCharacterScreenPage(CHARACTER_PAGE_INVENTORY);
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

void ShopScreen::playHouseGoodbyeSpeech() {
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

std::optional<PopupSubject> ShopScreen::popupSubjectAt(Pointi point) {
    int slot = _shelves.itemAt(point);
    return slot >= 0 ? itemSubject(shopItem(slot)) : std::nullopt;
}

void ShopScreen::processStealingResult(int stealingResult, int fineToAdd) {  // not working properly??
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

std::optional<HouseNotice> ShopScreen::proprietorNotice(const HousePageWidget &page) const {
    if (page.dialogue() == DIALOGUE_SHOP_DISPLAY_EQUIPMENT)
        return std::nullopt;
    if (std::optional<HouseNotice> result = HouseScreen::proprietorNotice(page))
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

std::optional<std::string> ShopScreen::proprietorTopicText(DialogueId topic) const {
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
        return HouseScreen::proprietorTopicText(topic);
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

void ShopScreen::updateWidgets() {
    DialogueId dialogue = gui()->isLive(page()) ? currentDialogue() : DIALOGUE_NULL; // The character screen can be over the wares.
    _shelves.setVisible(dialogue == DIALOGUE_SHOP_BUY_STANDARD || dialogue == DIALOGUE_SHOP_BUY_SPECIAL);
    if (_shelves.isVisible()) {
        for (int slot = 0; slot < itemAmountInShop[buildingType()]; slot++) {
            bool isSold = shopItem(slot)->itemId == ITEM_NULL;
            _shelves.setItem(slot, isSold ? nullptr : shop_ui_items_in_store[slot], isSold ? Pointi() : shelfPosition(slot));
        }
    }

    bool showsInventory = pParty->hasActiveCharacter() && // The last one ready can drink a potion in the shop.
                          (dialogue == DIALOGUE_SHOP_DISPLAY_EQUIPMENT || dialogue == DIALOGUE_SHOP_SELL ||
                           dialogue == DIALOGUE_SHOP_IDENTIFY || dialogue == DIALOGUE_SHOP_REPAIR);
    _inventory.setVisible(showsInventory);
    if (showsInventory) {
        _inventory.setInventory(&pParty->activeCharacter().inventory);
        _inventory.setTrimmed(viewFrameFits(viewPanel()->frameStyle(), InventoryWidget::TRIMMED_SIZE, gameScreen()->viewSlot()));
    }
    setCoveringScene(showsInventory ? std::optional(_inventory.artSize()) : std::nullopt);
    HouseScreen::updateWidgets();
}

std::optional<std::string> ShopScreen::statusPrompt() const {
    std::optional<LstrId> prompt = canCharacterAct() ? promptForTopic(currentDialogue()) : std::nullopt;
    return prompt ? std::optional<std::string>(localization->str(*prompt)) : std::nullopt;
}

std::optional<HouseNotice> ShopScreen::serviceNotice() const {
    InventoryEntry entry = inventoryEntryUnderMouse();
    if (!entry)
        return std::nullopt;

    Item *item = entry.get();
    auto say = [&](std::string_view phrase, ShopAction screen) {
        return HouseNotice(BuildDialogueString(phrase, pParty->activeCharacterIndex(), houseNpcs[currentHouseNpc].npc, item, houseId(), screen), colorTable.White);
    };
    auto phraseFor = [&](ShopAction screen) {
        return pParty->activeCharacter().SelectPhrasesTransaction(item, buildingType(), houseId(), screen);
    };
    switch (currentDialogue()) {
      case DIALOGUE_SHOP_SELL:
        return say(pMerchantsSellPhrases[phraseFor(SHOP_ACTION_SELL)], SHOP_ACTION_SELL);
      case DIALOGUE_SHOP_IDENTIFY:
        return say(item->IsIdentified() ? "%24" : pMerchantsIdentifyPhrases[phraseFor(SHOP_ACTION_IDENTIFY)], SHOP_ACTION_IDENTIFY);
      case DIALOGUE_SHOP_REPAIR:
        return item->flags & ITEM_BROKEN ? std::optional(say(pMerchantsRepairPhrases[phraseFor(SHOP_ACTION_REPAIR)], SHOP_ACTION_REPAIR)) : std::nullopt;
      default:
        return std::nullopt;
    }
}

std::optional<HouseNotice> ShopScreen::waresNotice() const {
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
        phrase = pMerchantsBuyPhrases[pParty->activeCharacter().SelectPhrasesTransaction(item, buildingType(), houseId(), SHOP_ACTION_BUY)];
    return HouseNotice(BuildDialogueString(phrase, pParty->activeCharacterIndex(), houseNpcs[currentHouseNpc].npc, item, houseId(), SHOP_ACTION_BUY), colorTable.White);
}

InventoryEntry ShopScreen::inventoryEntryUnderMouse() const {
    return pParty->activeCharacter().inventory.entry(mapToInventoryGrid(_inventory.mousePoint(), Pointi(0, 0))); // Another character can be active since the last frame.
}

Item *ShopScreen::shopItem(int slot) const {
    return currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL ? &pParty->specialItemsInShops[houseId()][slot] : &pParty->standartItemsInShops[houseId()][slot];
}
