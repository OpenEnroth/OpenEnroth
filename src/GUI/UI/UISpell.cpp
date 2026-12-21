#include "UISpell.h"

#include <array>
#include <cassert>

#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIMessageQueue.h"

#include "Io/Mouse.h"

#include "Utility/String/Format.h"

#include "UIStatusBar.h"
#include "Engine/Graphics/Viewport.h"

static void pickActor() {
    Pid pid = engine->PickMouseForTargeting().pid;
    if (pid.type() == OBJECT_Actor) {
        spellTargetPicked(pid, -1);
        closeTargetedSpellWindow();
    }
}

static void pickTelekinesisTarget() {
    engine->_messageQueue->clear();
    Pid pid = engine->PickMouseForTargeting().pid;
    ObjectType type = pid.type();
    int id = pid.id();
    bool interactionPossible = false;
    if (type == OBJECT_Actor)
        interactionPossible = pActors[id].aiState == Dead;
    if (type == OBJECT_Sprite)
        interactionPossible = !(pObjectTable->pObjects[pSpriteObjects[id].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE);
    if (type == OBJECT_Decoration)
        interactionPossible = pLevelDecorations[id].uEventID != 0 || pLevelDecorations[id].IsInteractive();
    if (type == OBJECT_Face) {
        if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
            BLVFace *pBLVFace = &pOutdoor->faces[id];
            interactionPossible = (pBLVFace->Clickable() && pBLVFace->eventId);
        } else { // Indoor
            BLVFace *pBLVFace = &pIndoor->faces[id];
            interactionPossible = pBLVFace->Clickable() && pBLVFace->eventId;
        }
    }
    if (interactionPossible) {
        spellTargetPicked(pid, -1);
        closeTargetedSpellWindow();
    }
}

static void pickCharacter(int index) {
    engine->_messageQueue->clear();
    if (IsEnchantingInProgress) {
        // Change character while enchanting is active
        // TODO(Nik-RE-dev): need separate handler
        pParty->setActiveCharacterIndex(index);
    } else {
        spellTargetPicked(Pid(), index);
        closeTargetedSpellWindow();
    }
}

static void pickHireling(int slot) {
    FlatHirelings buf;
    buf.Prepare();
    int flatHirelingId = pParty->hirelingScrollPosition + slot;
    if (flatHirelingId >= buf.Size())
        return; // Can't cast sacrifice on an empty slot.

    engine->_messageQueue->clear();
    spellTargetPicked(Pid(), slot);
    closeTargetedSpellWindow();
}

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
    targetView(&pickActor);
}

TargetedSpellUI_ActorOrCharacter::TargetedSpellUI_ActorOrCharacter(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetCharacters();
    targetView(&pickActor);
}

TargetedSpellUI_Telekinesis::TargetedSpellUI_Telekinesis(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetView(&pickTelekinesisTarget);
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
        button.clicked().connect(this, [i] { pickCharacter(i); });
        button.setAction(actions[i]);
        button.setSize({71, 71});
        band().addChild(&button, {lefts[i], 34});
        addWidgetButton(&button);
    }
}

void TargetedSpellUI::targetView(void (*pickTarget)()) {
    _view.setId("CastSpell_View");
    _view.clicked().connect(this, pickTarget);
    world().addChild(&_view, 0, 0);
    addWidgetButton(&_view);
}

void TargetedSpellUI::targetHirelings() {
    static constexpr std::array<InputAction, 2> actions = {INPUT_ACTION_SELECT_NPC_1, INPUT_ACTION_SELECT_NPC_2};
    for (int i = 0; i < _hirelings.size(); i++) {
        Button &hireling = _hirelings[i];
        hireling.setId(fmt::format("CastSpell_Hireling{}", i + 1));
        hireling.clicked().connect(this, [i] { pickHireling(i); });
        hireling.setAction(actions[i]);
        hireling.setSize({64, 74});
        info().addChild(&hireling, {23 + 70 * i, 19});
        addWidgetButton(&hireling);
    }
    _arrows[0].setId("CastSpell_HirelingsLeft");
    _arrows[0].clicked().connect(this, [] { gameScreen()->scrollHirelingsLeft(); });
    _arrows[1].setId("CastSpell_HirelingsRight");
    _arrows[1].clicked().connect(this, [] { gameScreen()->scrollHirelingsRight(); });
    for (int i = 0; i < _arrows.size(); i++) {
        Button &arrow = _arrows[i];
        arrow.setSize((i == 0 ? ui_btn_npc_left : ui_btn_npc_right)->size());
        info().addChild(&arrow, {i == 0 ? 1 : 158, 48});
        addWidgetButton(&arrow);
    }
}
