#include "TownHallScreen.h"

#include <algorithm>
#include <cassert>
#include <optional>
#include <vector>
#include <string>

#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Localization.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Party.h"

#include "GUI/GUIWindow.h"

#include "Engine/Random/Random.h"

#include "Library/Color/ColorTable.h"

#include "HouseScreen.h"

void TownHallScreen::buildPage(HousePageWidget *page) {
    if (page->dialogue() == DIALOGUE_MAIN) {
        addTopics(page, {DIALOGUE_TOWNHALL_BOUNTY_HUNT, DIALOGUE_TOWNHALL_PAY_FINE}, colorTable.PaleCanary, DIALOGUE_OPTIONS_DENSE);
    } else if (page->dialogue() == DIALOGUE_TOWNHALL_PAY_FINE) {
        page->addText([] { return fmt::format("{}\n{}", localization->str(LSTR_PAY), localization->str(LSTR_HOW_MUCH)); }, colorTable.PaleCanary);
        addAmount(page);
    } else if (page->dialogue() != DIALOGUE_TOWNHALL_BOUNTY_HUNT) {
        HouseScreen::buildPage(page);
        return;
    }
    page->addText([] { return fmt::format("{}: {}", localization->str(LSTR_CURRENT_FINE), pParty->uFine); }, colorTable.PaleCanary);
}

std::optional<std::string> TownHallScreen::proprietorTopicText(DialogueId topic) const {
    if (topic == DIALOGUE_TOWNHALL_BOUNTY_HUNT)
        return localization->str(LSTR_BOUNTY_HUNT);
    return pParty->uFine ? std::optional<std::string>(localization->str(LSTR_PAY_FINE)) : std::nullopt;
}

std::string TownHallScreen::spokenText() const {
    return currentDialogue() == DIALOGUE_TOWNHALL_BOUNTY_HUNT ? bountyHuntingText() : HouseScreen::spokenText();
}

void TownHallScreen::payFine(int amount) {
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

TopicResult TownHallScreen::houseDialogueOptionSelected(DialogueId option) {
    if (option == DIALOGUE_TOWNHALL_BOUNTY_HUNT)
        bountyHuntingDialogueOptionClicked();
    return HouseScreen::houseDialogueOptionSelected(option);
}

void TownHallScreen::amountEntered(int amount) {
    payFine(amount);
}

MonsterId TownHallScreen::randomMonsterForHunting(HouseId townhall) {
    while (true) {
        MonsterId result = grng->randomSample(allMonsters());
        if (isBountyHuntable(monsterTypeForMonsterId(result), townhall))
            return result;
    }
}

void TownHallScreen::bountyHuntingDialogueOptionClicked() {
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

std::string TownHallScreen::bountyHuntingText() const {
    assert(!_bountyHuntText.empty());

    // This happens when you claim a bounty and revisit the town hall the same month.
    // Assumes _bountyHuntText is already containing the "someone has already" text (pNPCTopics[353]).
    if (_bountyHuntMonsterId == MONSTER_INVALID)
        return _bountyHuntText;

    // TODO(captainurist): what do we do with exceptions inside fmt?
    std::string name = fmt::format("{::}{}{::}", colorTable.PaleCanary.tag(), pMonsterStats->infos[_bountyHuntMonsterId].name, colorTable.White.tag());
    return fmt::sprintf(_bountyHuntText, name, 100 * pMonsterStats->infos[_bountyHuntMonsterId].level); // NOLINT: this is not ::sprintf.
}
