#include "TownHall.h"

#include <cassert>
#include <cstdint>
#include <vector>
#include <string>

#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Party.h"
#include "Engine/mm7_data.h"
#include "Engine/Engine.h"

#include "GUI/GUIMessageQueue.h"
#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"
#include "GUI/UI/UIHouses.h"

#include "Io/KeyboardActionMapping.h"

#include "Library/Serialization/Serialization.h"

#include "Engine/Random/Random.h"

#include "Engine/AssetsManager.h"

void GUIWindow_TownHall::mainDialogue() {
    Recti townHall_window = this->frameRect;
    townHall_window.x = SIDE_TEXT_BOX_POS_X;
    townHall_window.w = SIDE_TEXT_BOX_WIDTH;

    std::vector<std::string> optionsText = {localization->str(LSTR_BOUNTY_HUNT)};
    std::string fine_str = fmt::format("{}: {}", localization->str(LSTR_CURRENT_FINE), pParty->uFine);
    DrawTitleText(assets->pFontArrus.get(), 0, 260, colorTable.PaleCanary, fine_str, 3, townHall_window);
    if (pParty->uFine > 0)
        optionsText.push_back(localization->str(LSTR_PAY_FINE));

    drawOptions(optionsText, colorTable.PaleCanary, 170, true);
}

void GUIWindow_TownHall::bountyHuntDialogue() {
    Recti townHall_window = this->frameRect;
    townHall_window.x = SIDE_TEXT_BOX_POS_X;
    townHall_window.w = SIDE_TEXT_BOX_WIDTH;

    std::string fine_str = fmt::format("{}: {}", localization->str(LSTR_CURRENT_FINE), pParty->uFine);
    DrawTitleText(assets->pFontArrus.get(), 0, 260, colorTable.PaleCanary, fine_str, 3, townHall_window);

    current_npc_text = bountyHuntingText();
    DrawDialoguePanel(current_npc_text);
}

void GUIWindow_TownHall::payFineDialogue() {
    Recti townHall_window = this->frameRect;
    townHall_window.x = SIDE_TEXT_BOX_POS_X;
    townHall_window.w = SIDE_TEXT_BOX_WIDTH;

    std::string fine_str = fmt::format("{}: {}", localization->str(LSTR_CURRENT_FINE), pParty->uFine);
    DrawTitleText(assets->pFontArrus.get(), 0, 260, colorTable.PaleCanary, fine_str, 3, townHall_window);

    if (keyboard_input_status == WINDOW_INPUT_IN_PROGRESS) {
        DrawTitleText(assets->pFontArrus.get(), 0, 146, colorTable.PaleCanary,
                                      fmt::format("{}\n{}", localization->str(LSTR_PAY), localization->str(LSTR_HOW_MUCH)), 3, townHall_window);
        DrawTitleText(assets->pFontArrus.get(), 0, 186, colorTable.White, keyboardInputHandler->GetTextInput(), 3, townHall_window);
        DrawFlashingInputCursor(assets->pFontArrus->GetLineWidth(keyboardInputHandler->GetTextInput()) / 2 + 80, 185, assets->pFontArrus.get(), townHall_window);
        return;
    } else if (keyboard_input_status == WINDOW_INPUT_CONFIRMED) {
        int64_t sum = 0;
        if (tryDeserialize(keyboardInputHandler->GetTextInput(), &sum) && sum > 0) { // The text may be empty.
            int party_gold = pParty->GetGold();
            if (sum > party_gold) {
                // TODO(Nik-RE-dev): game resources does not contain such sounds for town halls
                playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
                sum = party_gold;
            }

            if (sum > 0) {
                int required_sum = pParty->GetFine();
                if (sum > required_sum)
                    sum = required_sum;

                pParty->TakeGold(sum);
                pParty->TakeFine(sum);
                if (pParty->hasActiveCharacter())
                    pParty->activeCharacter().playReaction(SPEECH_BANK_DEPOSIT);
            }
        }
    }
    keyboard_input_status = WINDOW_INPUT_NONE;
    engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 1, 0);
}

void GUIWindow_TownHall::houseSpecificDialogue() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        mainDialogue();
        break;
      case DIALOGUE_TOWNHALL_BOUNTY_HUNT:
        bountyHuntDialogue();
        break;
      case DIALOGUE_TOWNHALL_PAY_FINE:
        payFineDialogue();
        break;
      default:
        break;
    }
}

TopicResult GUIWindow_TownHall::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_TOWNHALL_BOUNTY_HUNT) {
        bountyHuntingDialogueOptionClicked();
    } else if (option == DIALOGUE_TOWNHALL_PAY_FINE) {
        keyboardInputHandler->StartTextInput(TEXT_INPUT_NUMBER, 10, this);
    }
    return GUIWindow_House::houseDialogueOptionSelected(option);
}

std::vector<DialogueId> GUIWindow_TownHall::listDialogueOptions() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        if (pParty->uFine) {
            return {DIALOGUE_TOWNHALL_BOUNTY_HUNT, DIALOGUE_TOWNHALL_PAY_FINE};
        } else {
            return {DIALOGUE_TOWNHALL_BOUNTY_HUNT};
        }
      default:
        return {};
    }
}

MonsterId GUIWindow_TownHall::randomMonsterForHunting(HouseId townhall) {
    while (true) {
        MonsterId result = grng->randomSample(allMonsters());
        if (isBountyHuntable(monsterTypeForMonsterId(result), townhall))
            return result;
    }
}

void GUIWindow_TownHall::bountyHuntingDialogueOptionClicked() {
    HouseId house = houseId();

    // Generate new bounty
    if (pParty->PartyTimes.bountyHuntNextGenTime[house] < pParty->GetPlayingTime()) {
        pParty->monster_for_hunting_killed[house] = false;
        pParty->PartyTimes.bountyHuntNextGenTime[house] = Time::fromMonths(pParty->GetPlayingTime().toMonths() + 1);
        pParty->monster_id_for_hunting[house] = randomMonsterForHunting(house);
    }

    _bountyHuntMonsterId = pParty->monster_id_for_hunting[house];

    if (!pParty->monster_for_hunting_killed[house]) {
        if (pParty->monster_id_for_hunting[house] != MONSTER_INVALID) {
            _bountyHuntText = pNPCTopics[351].pText; // "This month's bounty is on a %s..."
        } else {
            _bountyHuntText = pNPCTopics[353].pText; // "Someone has already claimed the bounty this month..."
        }
    } else {
        // Get prize
        if (pParty->monster_id_for_hunting[house] != MONSTER_INVALID) {
            int bounty = 100 * pMonsterStats->infos[pParty->monster_id_for_hunting[house]].level;

            pParty->partyFindsGold(bounty, GOLD_RECEIVE_SHARE);
            for (Character &player : pParty->pCharacters)
                player.giveAward(AWARD_BOUNTIES_COLLECTED);
            pParty->uNumBountiesCollected += bounty;
            pParty->monster_id_for_hunting[house] = MONSTER_INVALID;
            pParty->monster_for_hunting_killed[house] = false;
        }

        _bountyHuntText = pNPCTopics[352].pText; // "Congratulations on defeating the %s! Here is the %lu gold reward..."
    }
}

std::string GUIWindow_TownHall::bountyHuntingText() {
    assert(!_bountyHuntText.empty());

    // This happens when you claim a bounty and revisit the town hall the same month.
    // Assumes _bountyHuntText is already containing the "someone has already" text (pNPCTopics[353]).
    if (_bountyHuntMonsterId == MONSTER_INVALID)
        return _bountyHuntText;

    // TODO(captainurist): what do we do with exceptions inside fmt?
    std::string name = fmt::format("{::}{}{::}", colorTable.PaleCanary.tag(), pMonsterStats->infos[_bountyHuntMonsterId].name, colorTable.White.tag());
    return fmt::sprintf(_bountyHuntText, name, 100 * pMonsterStats->infos[_bountyHuntMonsterId].level); // NOLINT: this is not ::sprintf.
}
