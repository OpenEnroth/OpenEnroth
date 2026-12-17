#include "UISpell.h"

#include <array>
#include <cassert>

#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Timer.h"

#include "Io/Mouse.h"

#include "Utility/String/Format.h"

#include "UIStatusBar.h"
#include "Engine/Graphics/Viewport.h"

TargetedSpellUI::TargetedSpellUI(WindowType windowType, CastSpellInfo *spellInfo, CharacterInput characters)
    : GameScreenOverlay(windowType, characters), _spellInfo(spellInfo) {
    assert(spellInfo);

    gameTimer->setPaused(true);
    mouse->SetCursorImage("MICON2");
    engine->_statusBar->setEvent(LSTR_SELECT_TARGET);
}

TargetedSpellUI_Hirelings::TargetedSpellUI_Hirelings(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetHirelings();
}

TargetedSpellUI_Character::TargetedSpellUI_Character(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetCharacters();
}

TargetedSpellUI_Actor::TargetedSpellUI_Actor(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetView(UIMSG_CastSpell_TargetActor);
}

TargetedSpellUI_ActorOrCharacter::TargetedSpellUI_ActorOrCharacter(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetCharacters();
    targetView(UIMSG_CastSpell_TargetActorBuff);
}

TargetedSpellUI_Telekinesis::TargetedSpellUI_Telekinesis(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetView(UIMSG_CastSpell_Telekinesis);
}

void TargetedSpellUI::targetCharacters() {
    // TODO(pskelton): why is position / size different to normal character buttons. These are 72 by 72 circles
    // where the game portraits are 64 by 82 ovals, and their centers sit 18, 16, 16 and 11 pixels right of the
    // portrait's left edge, where the game buttons hold a constant 27 to 28. That offset should be the same for
    // all four.
    static constexpr std::array<int, 4> lefts = {16, 129, 244, 354};
    static constexpr std::array<InputAction, 4> actions = {INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2,
                                                           INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4};
    for (int i = 0; i < _characters.size(); i++) {
        OvalButton &button = _characters[i];
        button.setId(fmt::format("CastSpell_Character{}", i + 1));
        button.setMessage(UIMSG_CastSpell_TargetCharacter, i);
        button.setAction(actions[i]);
        button.setSize({72, 72}); // Vanilla's buttons take a unit more than their size, these were 71 by 71.
        band().addChild(&button, {lefts[i], 34});
        addWidgetButton(&button);
    }
}

void TargetedSpellUI::targetView(UIMessageType message) {
    _view.setId("CastSpell_View");
    _view.setMessage(message, 0);
    world().addChild(&_view, 0, 0);
    addWidgetButton(&_view);
}

void TargetedSpellUI::targetHirelings() {
    static constexpr std::array<InputAction, 2> actions = {INPUT_ACTION_SELECT_NPC_1, INPUT_ACTION_SELECT_NPC_2};
    for (int i = 0; i < _hirelings.size(); i++) {
        Button &hireling = _hirelings[i];
        hireling.setMessage(UIMSG_CastSpell_Hireling, i);
        hireling.setAction(actions[i]);
        hireling.setSize({65, 75}); // Vanilla's 64 by 74 and a unit, like the characters.
        info().addChild(&hireling, {23 + 70 * i, 19});
        addWidgetButton(&hireling);
    }
    for (int i = 0; i < _arrows.size(); i++) {
        Button &arrow = _arrows[i];
        Sizei size = (i == 0 ? ui_btn_npc_left : ui_btn_npc_right)->size();
        arrow.setMessage(UIMSG_ScrollNPCPanel, i);
        arrow.setSize({size.w + 1, size.h + 1}); // The arrow's art and a unit, like the characters.
        info().addChild(&arrow, {i == 0 ? 1 : 158, 48});
        addWidgetButton(&arrow);
    }
}
