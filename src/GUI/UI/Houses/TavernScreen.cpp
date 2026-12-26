#include "TavernScreen.h"

#include <cassert>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/RestScreen.h"
#include "GUI/UI/GameScreen/StatusBar.h"
#include "GUI/GUIFont.h"

#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/mm7_data.h"
#include "Engine/Engine.h"

#include "Arcomage/Arcomage.h"
#include "Engine/Graphics/Viewport.h"

#include "Media/MediaPlayer.h"

#include "Library/Color/ColorTable.h"

std::optional<std::string> TavernScreen::proprietorTopicText(DialogueId topic) const {
    const HouseData &house = houseTable[houseId()];
    switch (topic) {
      case DIALOGUE_TAVERN_REST:
        return localization->format(LSTR_RENT_ROOM_FOR_D_GOLD, PriceCalculator::tavernRoomCostForPlayer(&pParty->activeCharacter(), house));
      case DIALOGUE_TAVERN_BUY_FOOD:
        return localization->format(LSTR_FILL_PACKS_TO_D_DAYS_FOR_D_GOLD, static_cast<int>(house.fPriceMultiplier),
                                    PriceCalculator::tavernFoodCostForPlayer(&pParty->activeCharacter(), house));
      case DIALOGUE_TAVERN_ARCOMAGE_MAIN:
        return localization->str(LSTR_PLAY_ARCOMAGE);
      case DIALOGUE_TAVERN_ARCOMAGE_RULES:
        return localization->str(LSTR_RULES);
      case DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS:
        return localization->str(LSTR_VICTORY_CONDITIONS);
      case DIALOGUE_TAVERN_ARCOMAGE_RESULT:
        return pParty->hasItem(ITEM_QUEST_ARCOMAGE_DECK) ? std::optional<std::string>(localization->str(LSTR_PLAY)) : std::nullopt;
      default:
        return HouseScreen::proprietorTopicText(topic);
    }
}

std::optional<HouseNotice> TavernScreen::proprietorNotice(const HousePageWidget &page) const {
    switch (page.dialogue()) {
      case DIALOGUE_TAVERN_ARCOMAGE_RULES:
      case DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS:
      case DIALOGUE_TAVERN_ARCOMAGE_RESULT:
        return std::nullopt;
      default:
        return HouseScreen::proprietorNotice(page);
    }
}

std::string TavernScreen::spokenText() const {
    switch (currentDialogue()) {
      case DIALOGUE_TAVERN_ARCOMAGE_RULES:
        return pNPCTopics[354].pText;
      case DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS:
        return pNPCTopics[arcomageTopicForTavern(houseId())].pText;
      default:
        return HouseScreen::spokenText();
    }
}

static std::string arcomageResultText() {
    if (pArcomageGame->isInProgress())
        return {};
    if (!pArcomageGame->_gameWinner)
        return localization->str(LSTR_A_TIE);
    return localization->str(pArcomageGame->_gameWinner == 1 ? LSTR_YOU_WON : LSTR_YOU_LOST);
}

/**
 * Leaves the tavern for the rest screen and starts to rest there.
 *
 * @param tavern                        The tavern.
 * @param still                         Still of the tavern's movie to show around the rest screen, or null.
 */
static void rentRoom(HouseId tavern, std::shared_ptr<GraphicsImage> still) {
    assert(isTavern(tavern));

    window_SpeakInHouse.reset();
    auto rest = std::make_unique<RestScreen>();
    rest->setBackdrop(std::move(still));
    pGUIWindow_CurrentMenu = std::move(rest);

    remainingRestTime = timeUntilDawn() + Duration::fromHours(1);
    if (tavern == HOUSE_TAVERN_DEYJA || tavern == HOUSE_TAVERN_PIT || tavern == HOUSE_TAVERN_MOUNT_NIGHON)
        remainingRestTime = remainingRestTime + Duration::fromHours(12);
    currentRestType = REST_HEAL;
    pParty->restAndHeal();
    pParty->days_played_without_rest = 0;
    for (Character &character : pParty->pCharacters)
        character.conditions.set(CONDITION_SLEEP, Time::fromTicks(1));
}

TopicResult TavernScreen::payForRoom() {
    int pPriceRoom = PriceCalculator::tavernRoomCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]);

    if (pParty->GetGold() >= pPriceRoom) {
        pParty->TakeGold(pPriceRoom);
        playHouseSound(houseId(), HOUSE_SOUND_TAVERN_RENT_ROOM);
        goBackToFirstPage();
        playHouseGoodbyeSpeech();
        std::shared_ptr<GraphicsImage> still = pMediaPlayer->houseMovieStill();
        pMediaPlayer->Unload();

        rentRoom(houseId(), std::move(still));
        return TOPIC_OPENED;
    }
    engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
    playHouseSound(houseId(), HOUSE_SOUND_TAVERN_NOT_ENOUGH_GOLD);
    return TOPIC_ACTED;
}

void TavernScreen::buyFood() {
    int pPriceFood = PriceCalculator::tavernFoodCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]);

    if ((double)pParty->GetFood() >= houseTable[houseId()].fPriceMultiplier) {
        engine->_statusBar->setEvent(LSTR_YOUR_PACKS_ARE_ALREADY_FULL);
        if (pParty->hasActiveCharacter())
            pParty->activeCharacter().playReaction(SPEECH_PACKS_FULL);
        return;
    }
    if (pParty->GetGold() >= pPriceFood) {
        pParty->TakeGold(pPriceFood);
        pParty->SetFood(houseTable[houseId()].fPriceMultiplier);
        playHouseSound(houseId(), HOUSE_SOUND_TAVERN_BUY_FOOD);
        return;
    }
    engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
    playHouseSound(houseId(), HOUSE_SOUND_TAVERN_NOT_ENOUGH_GOLD);
}

static void playArcomage() {
    BackToHouseMenu();
    ArcomageGame::startGame();
    pArcomageGame->_screen = std::make_unique<ArcomageScreen>();
}

TopicResult TavernScreen::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_TAVERN_REST)
        return payForRoom();
    if (option == DIALOGUE_TAVERN_BUY_FOOD) {
        buyFood();
        return TOPIC_ACTED;
    }

    TopicResult result = HouseScreen::houseDialogueOptionSelected(option);
    if (option == DIALOGUE_TAVERN_ARCOMAGE_RESULT)
        playArcomage();
    return result;
}

void TavernScreen::buildPage(HousePageWidget *page) {
    switch (page->dialogue()) {
      case DIALOGUE_MAIN:
        if (houseId() == HOUSE_TAVERN_EMERALD_ISLAND) {
            addTopics(page, {DIALOGUE_TAVERN_REST, DIALOGUE_TAVERN_BUY_FOOD, DIALOGUE_LEARN_SKILLS}, colorTable.PaleCanary);
        } else {
            addTopics(page, {DIALOGUE_TAVERN_REST, DIALOGUE_TAVERN_BUY_FOOD, DIALOGUE_LEARN_SKILLS, DIALOGUE_TAVERN_ARCOMAGE_MAIN}, colorTable.PaleCanary);
        }
        break;
      case DIALOGUE_LEARN_SKILLS:
        addSkills(page, {DIALOGUE_LEARN_STEALING, DIALOGUE_LEARN_TRAP_DISARM, DIALOGUE_LEARN_PERCEPTION}, colorTable.PaleCanary);
        break;
      case DIALOGUE_TAVERN_ARCOMAGE_MAIN:
        addTopics(page, {DIALOGUE_TAVERN_ARCOMAGE_RULES, DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS, DIALOGUE_TAVERN_ARCOMAGE_RESULT}, colorTable.PaleCanary);
        break;
      case DIALOGUE_TAVERN_ARCOMAGE_RESULT:
        page->addText(&arcomageResultText, colorTable.PaleCanary);
        break;
      default:
        HouseScreen::buildPage(page);
        break;
    }
}
