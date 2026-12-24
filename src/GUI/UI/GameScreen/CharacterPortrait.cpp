#include "CharacterPortrait.h"

#include <array>
#include <optional>
#include <string>

#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"
#include "Engine/Party.h"

#include "GUI/UI/Popups/PartyPopups.h"

#include "Io/InputEnums.h"

static std::string characterStatusText(int characterIndex) {
    Character *character = &pParty->pCharacters[characterIndex];
    return fmt::format("{}: {}", NameAndTitle(character->name, character->classType),
        localization->characterConditionName(character->GetMajorConditionIdx()));
}

CharacterPortrait::CharacterPortrait(int index) : _index(index) {
    static constexpr std::array<InputAction, 4> actions = {
        INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2, INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4
    };

    setId(fmt::format("Game_Character{}", index + 1));
    setActions({actions[index]});
    setFixedSize({63, 81});
    setHintFunction([index] { return characterStatusText(index); });
}

std::optional<PopupSubject> CharacterPortrait::popupSubjectAt(Pointi point) {
    return characterSubject(_index);
}

bool CharacterPortrait::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_RIGHT)
        return OvalButton::mousePressEvent(event);
    if (pParty->pPickedItem.itemId == ITEM_NULL || !pParty->hasActiveCharacter())
        return false;
    pParty->activeCharacter().useItem(_index, true);
    return true;
}
