#include "CharacterSlot.h"

#include <array>

#include "Engine/Engine.h"
#include "Engine/SpellFxRenderer.h"

#include "GUI/GUIWindow.h"

#include "Io/InputEnums.h"

#include "Media/MediaPlayer.h"

CharacterSlot::CharacterSlot(int index) :
    _index(index),
    _health({6, 50}, [index] { return GameUI_HealthManaText(index); }),
    _mana({6, 50}, [index] { return GameUI_HealthManaText(index); }) {
    static constexpr std::array<InputAction, 4> actions = {
        INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2, INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4
    };

    setSize({96, 85});
    _portrait.setId(fmt::format("Game_Character{}", index + 1));
    _portrait.setMessage(UIMSG_SelectCharacter, index);
    _portrait.setAction(actions[index]);
    _portrait.setSize({63, 81});
    _portrait.setHintFunction([index] { return GameUI_CharacterStatusText(index); });
    addChild(&_portrait, {6, 3});
    addChild(&_health, {0, 22});
    addChild(&_mana, {79, 22});
}

void CharacterSlot::paintBackground() {
    Pointi origin = rect().topLeft();
    GameUI_DrawCharacterSlot(_index, origin);
    if (!pMovie_Track)
        engine->spell_fx_renedrer->drawCharacterBuffAnim(_index, origin + Pointi(11, 5));
}
