#include "BankScreen.h"

#include <cassert>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "Library/Color/ColorTable.h"

std::optional<std::string> BankScreen::proprietorTopicText(DialogueId topic) const {
    return localization->str(topic == DIALOGUE_BANK_PUT_GOLD ? LSTR_DEPOSIT : LSTR_WITHDRAW);
}

void BankScreen::buildPage(HousePageWidget *page) {
    DialogueId dialogue = page->dialogue();
    if (dialogue == DIALOGUE_MAIN) {
        addTopics(page, {DIALOGUE_BANK_PUT_GOLD, DIALOGUE_BANK_GET_GOLD}, colorTable.PaleCanary, TOPICS_DENSE);
    } else if (dialogue == DIALOGUE_BANK_PUT_GOLD || dialogue == DIALOGUE_BANK_GET_GOLD) {
        page->addText([this, dialogue] { return fmt::format("{}\n{}", *proprietorTopicText(dialogue), localization->str(LSTR_HOW_MUCH)); }, colorTable.PaleCanary);
        addAmount(page, [this, dialogue](int amount) {
            if (dialogue == DIALOGUE_BANK_PUT_GOLD) {
                deposit(amount);
            } else {
                withdraw(amount);
            }
        });
    } else {
        HouseScreen::buildPage(page);
        return;
    }
    page->addText([] { return fmt::format("{}: {}", localization->str(LSTR_BALANCE), pParty->uNumGoldInBank); }, colorTable.PaleCanary);
}

void BankScreen::deposit(int amount) {
    int partyGold = pParty->GetGold();
    if (amount > partyGold) {
        playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
        amount = partyGold;
    }
    if (amount <= 0)
        return;

    pParty->TakeGold(amount);
    pParty->AddBankGold(amount);
    _transactionPerformed = true;
    if (pParty->hasActiveCharacter())
        pParty->activeCharacter().playReaction(SPEECH_BANK_DEPOSIT);
}

void BankScreen::withdraw(int amount) {
    int bankGold = pParty->GetBankGold();
    if (amount > bankGold) {
        playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
        amount = bankGold;
    }
    if (amount <= 0)
        return;

    pParty->TakeBankGold(amount);
    pParty->AddGold(amount);
    _transactionPerformed = true;
}

void BankScreen::playHouseGoodbyeSpeech() {
    if (_transactionPerformed)
        playHouseSound(houseId(), HOUSE_SOUND_BANK_GOODBYE);
}
