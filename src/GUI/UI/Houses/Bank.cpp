#include "Bank.h"

#include <cassert>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "GUI/GUIFont.h"

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"

#include "Io/KeyboardActionMapping.h"

std::optional<std::string> GUIWindow_Bank::proprietorTopicText(DialogueId topic) const {
    return localization->str(topic == DIALOGUE_BANK_PUT_GOLD ? LSTR_DEPOSIT : LSTR_WITHDRAW);
}

void GUIWindow_Bank::mainDialogue() {
    showColumnLine(220, fmt::format("{}: {}", localization->str(LSTR_BALANCE), pParty->uNumGoldInBank), colorTable.PaleCanary);
    layOutTopics(colorTable.PaleCanary, 146, DIALOGUE_OPTIONS_DENSE);
}

void GUIWindow_Bank::amountDialogue() {
    showColumnLine(220, fmt::format("{}: {}", localization->str(LSTR_BALANCE), pParty->uNumGoldInBank), colorTable.PaleCanary);
    if (!keyboardInputHandler->isTextInputActive(this))
        return;
    showColumnLine(146, fmt::format("{}\n{}", *proprietorTopicText(_currentDialogue), localization->str(LSTR_HOW_MUCH)), colorTable.PaleCanary);
    showColumnInput();
}

void GUIWindow_Bank::deposit(int amount) {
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

void GUIWindow_Bank::withdraw(int amount) {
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

TopicResult GUIWindow_Bank::houseDialogueOptionSelected(DialogueId option) {
    TopicResult result = GUIWindow_House::houseDialogueOptionSelected(option);
    if (option == DIALOGUE_BANK_PUT_GOLD || option == DIALOGUE_BANK_GET_GOLD)
        keyboardInputHandler->StartTextInput(TEXT_INPUT_NUMBER, 10, this);
    return result;
}

void GUIWindow_Bank::houseSpecificDialogue() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        mainDialogue();
        break;
      case DIALOGUE_BANK_PUT_GOLD:
      case DIALOGUE_BANK_GET_GOLD:
        amountDialogue();
        break;
      default:
        break;
    }
}

std::vector<DialogueId> GUIWindow_Bank::listDialogueOptions() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        return {DIALOGUE_BANK_PUT_GOLD, DIALOGUE_BANK_GET_GOLD};
      default:
        return {};
    }
}

void GUIWindow_Bank::playHouseGoodbyeSpeech() {
    if (_transactionPerformed)
        playHouseSound(houseId(), HOUSE_SOUND_BANK_GOODBYE);
}

void GUIWindow_Bank::textInputFinishedEvent(TextInputResult result) {
    assert(_currentDialogue == DIALOGUE_BANK_PUT_GOLD || _currentDialogue == DIALOGUE_BANK_GET_GOLD);
    if (result == TEXT_INPUT_CONFIRMED) {
        int amount = std::strtol(keyboardInputHandler->GetTextInput().c_str(), nullptr, 10);
        if (_currentDialogue == DIALOGUE_BANK_PUT_GOLD) {
            deposit(amount);
        } else {
            withdraw(amount);
        }
    }
    leavePage();
}
