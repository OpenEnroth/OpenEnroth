#include "Tavern.h"

#include <cassert>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GUI/UI/UIRest.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/GUIFont.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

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

std::optional<std::string> GUIWindow_Tavern::proprietorTopicText(DialogueId topic) const {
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
        return localization->str(LSTR_PLAY);
      default:
        return GUIWindow_House::proprietorTopicText(topic);
    }
}

void GUIWindow_Tavern::mainDialogue() {
    if (checkIfPlayerCanInteract())
        layOutTopics(colorTable.PaleCanary);
}

void GUIWindow_Tavern::arcomageRulesDialogue() {
    showSpokenText(pNPCTopics[354].pText);
}

void GUIWindow_Tavern::arcomageVictoryCondDialogue() {
    showSpokenText(pNPCTopics[arcomageTopicForTavern(houseId())].pText);
}

void GUIWindow_Tavern::arcomageResultDialogue() {
    if (pArcomageGame->isInProgress())
        return;
    std::string pText;
    if (pArcomageGame->_gameWinner) {
        if (pArcomageGame->_gameWinner == 1) {
            pText = localization->str(LSTR_YOU_WON);
        } else {
            pText = localization->str(LSTR_YOU_LOST);
        }
    } else {
        pText = localization->str(LSTR_A_TIE);
    }
    showColumnMessage(pText, colorTable.PaleCanary, COLUMN_MESSAGE_REPLY);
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
    auto rest = std::make_unique<GUIWindow_Rest>();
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

TopicResult GUIWindow_Tavern::payForRoom() {
    int pPriceRoom = PriceCalculator::tavernRoomCostForPlayer(&pParty->activeCharacter(), houseTable[houseId()]);

    if (pParty->GetGold() >= pPriceRoom) {
        pParty->TakeGold(pPriceRoom);
        playHouseSound(houseId(), HOUSE_SOUND_TAVERN_RENT_ROOM);
        setCurrentDialogue(DIALOGUE_NULL);
        houseDialogueGoBack();
        playHouseGoodbyeSpeech();
        std::shared_ptr<GraphicsImage> still = pMediaPlayer->houseMovieStill();
        pMediaPlayer->Unload();

        gui()->post([tavern = houseId(), still = std::move(still)] { rentRoom(tavern, still); }); // Destroys this window, which goes on using itself.
        return TOPIC_OPENED;
    }
    engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_GOLD);
    playHouseSound(houseId(), HOUSE_SOUND_TAVERN_NOT_ENOUGH_GOLD);
    return TOPIC_ACTED;
}

void GUIWindow_Tavern::buyFood() {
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
    back_to_game(); // Closes the popup of a right button that's held.
    BackToHouseMenu();
    pArcomageGame->_window = std::make_unique<GUIWindow_Arcomage>();
    ArcomageGame::PrepareArcomage();
}

TopicResult GUIWindow_Tavern::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_TAVERN_REST)
        return payForRoom();
    if (option == DIALOGUE_TAVERN_BUY_FOOD) {
        buyFood();
        return TOPIC_ACTED;
    }

    TopicResult result = GUIWindow_House::houseDialogueOptionSelected(option);
    if (option == DIALOGUE_TAVERN_ARCOMAGE_RESULT)
        playArcomage();
    return result;
}

void GUIWindow_Tavern::houseSpecificDialogue() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
      case DIALOGUE_TAVERN_ARCOMAGE_MAIN:
        mainDialogue();
        break;
      case DIALOGUE_TAVERN_ARCOMAGE_RULES:
        arcomageRulesDialogue();
        break;
      case DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS:
        arcomageVictoryCondDialogue();
        break;
      case DIALOGUE_TAVERN_ARCOMAGE_RESULT:
        arcomageResultDialogue();
        break;
      case DIALOGUE_LEARN_SKILLS:
        learnSkillsDialogue(colorTable.PaleCanary);
        break;
      default:
        break;
    }
}

std::vector<DialogueId> GUIWindow_Tavern::listDialogueOptions() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        if (houseId() == HOUSE_TAVERN_EMERALD_ISLAND) {
            return {DIALOGUE_TAVERN_REST, DIALOGUE_TAVERN_BUY_FOOD, DIALOGUE_LEARN_SKILLS};
        } else {
            return {DIALOGUE_TAVERN_REST, DIALOGUE_TAVERN_BUY_FOOD, DIALOGUE_LEARN_SKILLS, DIALOGUE_TAVERN_ARCOMAGE_MAIN};
        }
      case DIALOGUE_LEARN_SKILLS:
        return {DIALOGUE_LEARN_STEALING, DIALOGUE_LEARN_TRAP_DISARM, DIALOGUE_LEARN_PERCEPTION};
      case DIALOGUE_TAVERN_ARCOMAGE_MAIN:
        if (pParty->hasItem(ITEM_QUEST_ARCOMAGE_DECK)) {
            return {DIALOGUE_TAVERN_ARCOMAGE_RULES, DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS, DIALOGUE_TAVERN_ARCOMAGE_RESULT};
        } else {
            return {DIALOGUE_TAVERN_ARCOMAGE_RULES, DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS};
        }
      default:
        return {};
    }
}

void GUIWindow_Tavern::updateDialogueOnEscape() {
    if (_currentDialogue == DIALOGUE_TAVERN_ARCOMAGE_RULES ||
        _currentDialogue == DIALOGUE_TAVERN_ARCOMAGE_VICTORY_CONDITIONS ||
        _currentDialogue == DIALOGUE_TAVERN_ARCOMAGE_RESULT) {
        setCurrentDialogue(DIALOGUE_TAVERN_ARCOMAGE_MAIN);
        return;
    }
    if (_currentDialogue == DIALOGUE_MAIN) {
        setCurrentDialogue(DIALOGUE_NULL);
        return;
    }
    setCurrentDialogue(DIALOGUE_MAIN);
}
