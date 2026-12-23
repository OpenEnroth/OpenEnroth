#include "Bank.h"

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

std::optional<std::string> GUIWindow_Bank::topicText(DialogueId topic) const {
    return localization->str(topic == DIALOGUE_BANK_PUT_GOLD ? LSTR_DEPOSIT : LSTR_WITHDRAW);
}

void GUIWindow_Bank::mainDialogue() {
    showColumnLine(220, fmt::format("{}: {}", localization->str(LSTR_BALANCE), pParty->uNumGoldInBank), colorTable.PaleCanary);
    showOptions(colorTable.PaleCanary, 146, DIALOGUE_OPTIONS_DENSE);
}

void GUIWindow_Bank::putGoldDialogue() {
    showColumnLine(220, fmt::format("{}: {}", localization->str(LSTR_BALANCE), pParty->uNumGoldInBank), colorTable.PaleCanary);

    if (keyboard_input_status == WINDOW_INPUT_IN_PROGRESS) {
        showColumnLine(146, fmt::format("{}\n{}", localization->str(LSTR_DEPOSIT), localization->str(LSTR_HOW_MUCH)), colorTable.PaleCanary);
        showColumnInput();
        return;
    }
    if (keyboard_input_status == WINDOW_INPUT_CONFIRMED) { // TODO(captainurist): deposit where the typed amount is confirmed, not in the draw.
        int sum = std::strtol(keyboardInputHandler->GetTextInput().c_str(), nullptr, 10);
        if (sum <= 0) {
            defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
            return;
        }

        int party_gold = pParty->GetGold();
        if (sum > party_gold) {
            playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
            sum = party_gold;
        }

        if (sum > 0) {
            pParty->TakeGold(sum);
            pParty->AddBankGold(sum);
            _transactionPerformed = true;
            if (pParty->hasActiveCharacter())
                pParty->activeCharacter().playReaction(SPEECH_BANK_DEPOSIT);
        }
    }
    keyboard_input_status = WINDOW_INPUT_NONE;
    defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
}

void GUIWindow_Bank::getGoldDialogue() {
    showColumnLine(220, fmt::format("{}: {}", localization->str(LSTR_BALANCE), pParty->uNumGoldInBank), colorTable.PaleCanary);

    if (keyboard_input_status == WINDOW_INPUT_IN_PROGRESS) {
        showColumnLine(146, fmt::format("{}\n{}", localization->str(LSTR_WITHDRAW), localization->str(LSTR_HOW_MUCH)), colorTable.PaleCanary);
        showColumnInput();
        return;
    } else if (keyboard_input_status == WINDOW_INPUT_CONFIRMED) { // TODO(captainurist): withdraw where the typed amount is confirmed, not in the draw.
        keyboard_input_status = WINDOW_INPUT_NONE;
        int sum = std::strtol(keyboardInputHandler->GetTextInput().c_str(), nullptr, 10);
        if (sum <= 0) {
            defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
            return;
        }

        int bank_gold = pParty->GetBankGold();
        if (sum > bank_gold) {
            playHouseSound(houseId(), HOUSE_SOUND_GENERAL_NOT_ENOUGH_GOLD);
            sum = bank_gold;
        }

        if (sum > 0) {
            _transactionPerformed = true;
            pParty->TakeBankGold(sum);
            pParty->AddGold(sum);
        }
    }
    keyboard_input_status = WINDOW_INPUT_NONE;
    defer([this] { goBack(); }, DEFERRED_CALL_INPUT);
}

void GUIWindow_Bank::houseDialogueOptionSelected(DialogueId option) {
    _currentDialogue = option;
    if (option == DIALOGUE_BANK_PUT_GOLD || option == DIALOGUE_BANK_GET_GOLD)
        keyboardInputHandler->StartTextInput(TEXT_INPUT_NUMBER, 10, this);
}

void GUIWindow_Bank::houseSpecificDialogue() {
    switch (_currentDialogue) {
      case DIALOGUE_MAIN:
        mainDialogue();
        break;
      case DIALOGUE_BANK_PUT_GOLD:
        putGoldDialogue();
        break;
      case DIALOGUE_BANK_GET_GOLD:
        getGoldDialogue();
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
