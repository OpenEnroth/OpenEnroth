#include "ShopScreen.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <string>

#include "Engine/Data/AwardEnums.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/GUIDialogues.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/MerchantTable.h"

#include "GUI/GUIEnums.h"
#include "GUI/Widgets/GameText.h"
#include "GUI/Widgets/ItemGrid.h"
#include "GUI/Widgets/ItemPopup.h"
#include "GUI/Widgets/StatusBar.h"

#include "Io/KeyboardInputHandler.h"
#include "Media/Audio/AudioPlayer.h"

#include "Library/Color/ColorTable.h"

#include "CharacterScreen.h"
#include "GameScreen.h"
#include "OpenScreens.h"

bool isStealingModeActive() {
    return keyboardInputHandler->IsStealingToggled() && pParty->activeCharacter().CanSteal();
}

ShopScreen::ShopScreen(HouseId houseId) : WaresScreen(houseId), _inventory("House_Inventory") {
    _inventory.grid()->clicked().connect(this, &ShopScreen::clickInventory);
    _inventory.setVisible(false);
    scene()->addChild(&_inventory, {0, 0});
    _throwOutTimer.timeout().connect(this, &ShopScreen::goBack);
}

ShopScreen::~ShopScreen() = default;

void ShopScreen::updateWidgets() {
    DialogueId dialogue = currentDialogue();
    bool showsInventory = pParty->hasActiveCharacter() && // Nobody is active after the last ready character drinks a potion in the shop.
                          (dialogue == DIALOGUE_SHOP_DISPLAY_EQUIPMENT || dialogue == DIALOGUE_SHOP_SELL ||
                           dialogue == DIALOGUE_SHOP_IDENTIFY || dialogue == DIALOGUE_SHOP_REPAIR);
    _inventory.setVisible(showsInventory);
    if (showsInventory) {
        _inventory.setInventory(&pParty->activeCharacter().inventory);
        _inventory.setTrimmed(viewFrameFits(viewPanel()->frameStyle(), InventoryWidget::TRIMMED_SIZE, gameScreen()->viewSlot()));
    }
    setCoveringScene(showsInventory ? std::optional(_inventory.artSize()) : std::nullopt);
    WaresScreen::updateWidgets();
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

std::optional<std::string> ShopScreen::statusPrompt() const {
    std::optional<LstrId> prompt = canCharacterAct() ? promptForTopic(currentDialogue()) : std::nullopt;
    return prompt ? std::optional<std::string>(localization->str(*prompt)) : std::nullopt;
}

void ShopScreen::characterClicked(int index) {
    if (isWaresTopic(currentDialogue()) && pParty->hasActiveCharacter() && index == pParty->activeCharacterIndex()) {
        pGUIWindow_CurrentMenu = std::make_unique<CharacterScreen>(SCREEN_SHOP_INVENTORY, CHARACTER_PAGE_INVENTORY);
    } else {
        WaresScreen::characterClicked(index);
    }
}

void ShopScreen::processStealingResult(StealResult stealingResult, int fineToAdd) {
    assert(stealingResult != STEAL_NOTHING);

    int reputationDelta = 0;

    if (stealingResult == STEAL_BUSTED || stealingResult == STEAL_SUCCESS_BUSTED) {
        pParty->uFine = std::clamp(pParty->uFine + fineToAdd, 0, 4000000);
        if (pParty->uFine)
            for (Character &player : pParty->pCharacters)
                if (!player._achievedAwardsBits[AWARD_FINE])
                    player._achievedAwardsBits.set(AWARD_FINE);
        if (stealingResult == STEAL_SUCCESS_BUSTED) {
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
        WaresScreen::buildPage(page);
        break;
    }
}

std::optional<HouseNotice> ShopScreen::proprietorNotice(const HousePageWidget &page) const {
    if (page.dialogue() == DIALOGUE_SHOP_DISPLAY_EQUIPMENT)
        return std::nullopt;
    if (std::optional<HouseNotice> result = WaresScreen::proprietorNotice(page))
        return result;

    switch (page.dialogue()) {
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
        return WaresScreen::proprietorTopicText(topic);
    }
}

TopicResult ShopScreen::proprietorTopicSelected(DialogueId topic) {
    if (topic == DIALOGUE_SHOP_SELL || topic == DIALOGUE_SHOP_IDENTIFY || topic == DIALOGUE_SHOP_REPAIR) {
        pParty->placeHeldItemInInventoryOrDrop();
    }
    return WaresScreen::proprietorTopicSelected(topic);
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

bool ShopScreen::isWaresTopic(DialogueId topic) const {
    return topic == DIALOGUE_SHOP_BUY_STANDARD || topic == DIALOGUE_SHOP_BUY_SPECIAL;
}

Item *ShopScreen::ware(int slot) const {
    return currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL ? &pParty->specialItemsInShops[houseId()][slot] : &pParty->standartItemsInShops[houseId()][slot];
}

void ShopScreen::wareClicked(Item *item) {
    if (isStealingModeActive()) {
        stealItem(item);
    } else {
        WaresScreen::wareClicked(item);
    }
}

std::optional<PopupSubject> ShopScreen::warePopup(Item *item) const {
    return itemSubject(item);
}

std::string ShopScreen::warePhrase(Item *item) const {
    if (isStealingModeActive())
        return localization->str(LSTR_STEAL_24);
    return pMerchantsBuyPhrases[pParty->activeCharacter().SelectPhrasesTransaction(item, buildingType(), houseId(), SHOP_ACTION_BUY)];
}

Time &ShopScreen::restockTime() const {
    return pParty->PartyTimes.shopNextRefreshTime[houseId()];
}

void ShopScreen::restock() {
    generateShopItems(false);
    generateShopItems(true);
}

void ShopScreen::clickInventory() {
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

        default:
            // Do nothing
            break;
    }
}

void ShopScreen::stealItem(Item *item) {
    int difficulty = 0;
    if (engine->_currentLoadedMapId != MAP_INVALID)
        difficulty = pMapTable->pInfos[engine->_currentLoadedMapId].baseStealingFine;
    int fine = 0;
    StealResult result = pParty->activeCharacter().StealFromShop(item, difficulty, pParty->GetPartyReputation(), false, &fine);
    if (result == STEAL_NOTHING)
        return;
    if (result == STEAL_BUSTED) {
        processStealingResult(result, fine);
        return;
    }

    if (InventoryEntry entry = putIntoPack(item)) {
        entry->SetStolen();
        processStealingResult(result, fine);
        pParty->activeCharacter().playReaction(SPEECH_ITEM_BUY);
    }
}

std::optional<HouseNotice> ShopScreen::serviceNotice() const {
    InventoryEntry entry = inventoryEntryUnderMouse();
    if (!entry)
        return std::nullopt;

    Item *item = entry.get();
    auto say = [&](std::string_view phrase, ShopAction action) {
        return HouseNotice(BuildDialogueString(phrase, pParty->activeCharacterIndex(), houseNpcs[currentHouseNpc].npc, item, houseId(), action), colorTable.White);
    };
    auto phraseFor = [&](ShopAction action) {
        return pParty->activeCharacter().SelectPhrasesTransaction(item, buildingType(), houseId(), action);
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

InventoryEntry ShopScreen::inventoryEntryUnderMouse() const {
    return pParty->activeCharacter().inventory.entry(mapToInventoryGrid(_inventory.mousePoint(), Pointi(0, 0))); // Another character can be active since the last frame.
}
