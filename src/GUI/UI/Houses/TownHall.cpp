#include "TownHall.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <optional>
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

#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"
#include "GUI/UI/UIHouses.h"

#include "Io/KeyboardActionMapping.h"

#include "Engine/Random/Random.h"

#include "Engine/AssetsManager.h"

std::optional<std::string> GUIWindow_TownHall::proprietorTopicText(DialogueId topic) const {
    return localization->str(topic == DIALOGUE_TOWNHALL_BOUNTY_HUNT ? LSTR_BOUNTY_HUNT : LSTR_PAY_FINE);
}

void GUIWindow_TownHall::mainDialogue() {
    showColumnLine(260, fmt::format("{}: {}", localization->str(LSTR_CURRENT_FINE), pParty->uFine), colorTable.PaleCanary);
    layOutTopics(colorTable.PaleCanary, 170, DIALOGUE_OPTIONS_DENSE);
}

void GUIWindow_TownHall::bountyHuntDialogue() {
    showColumnLine(260, fmt::format("{}: {}", localization->str(LSTR_CURRENT_FINE), pParty->uFine), colorTable.PaleCanary);

    showSpokenText(bountyHuntingText());
}

void GUIWindow_TownHall::payFineDialogue() {
    showColumnLine(260, fmt::format("{}: {}", localization->str(LSTR_CURRENT_FINE), pParty->uFine), colorTable.PaleCanary);

    if (!keyboardInputHandler->isTextInputActive(this))
        return;
    showColumnLine(146, fmt::format("{}\n{}", localization->str(LSTR_PAY), localization->str(LSTR_HOW_MUCH)), colorTable.PaleCanary);
    showColumnInput();
}

void GUIWindow_TownHall::payFine(int amount) {
    int partyGold = pParty->GetGold();
    if (amount > partyGold) {
        // TODO(Nik-RE-dev): game resources does not contain such sounds for town halls
        playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
        amount = partyGold;
    }
    if (amount <= 0)
        return;

    amount = std::min(amount, pParty->GetFine());
    pParty->TakeGold(amount);
    pParty->TakeFine(amount);
    if (pParty->hasActiveCharacter())
        pParty->activeCharacter().playReaction(SPEECH_BANK_DEPOSIT);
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
    TopicResult result = GUIWindow_House::houseDialogueOptionSelected(option);
    if (option == DIALOGUE_TOWNHALL_BOUNTY_HUNT) {
        bountyHuntingDialogueOptionClicked();
    } else if (option == DIALOGUE_TOWNHALL_PAY_FINE) {
        keyboardInputHandler->StartTextInput(TEXT_INPUT_NUMBER, 10, this);
    }
    return result;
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

void GUIWindow_TownHall::textInputFinishedEvent(TextInputResult result) {
    assert(_currentDialogue == DIALOGUE_TOWNHALL_PAY_FINE);
    if (result == TEXT_INPUT_CONFIRMED)
        payFine(std::strtol(keyboardInputHandler->GetTextInput().c_str(), nullptr, 10));
    leavePage();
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
