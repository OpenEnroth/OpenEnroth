#include "UISpell.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <iterator>
#include <span>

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

#include "Io/Mouse.h"

#include "Utility/String/Format.h"

#include "GUI/Widgets/Gui.h"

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

static bool pickCharacter(int index) {
    if (IsEnchantingInProgress) {
        // Change character while enchanting is active
        // TODO(Nik-RE-dev): need separate handler
        pParty->setActiveCharacterIndex(index);
    } else {
        spellTargetPicked(Pid(), index);
        closeTargetedSpellWindow();
    }
    return true;
}

static void pickHireling(int slot) {
    FlatHirelings buf;
    buf.Prepare();
    int flatHirelingId = pParty->hirelingScrollPosition + slot;
    if (flatHirelingId >= buf.Size())
        return; // Can't cast sacrifice on an empty slot.

    spellTargetPicked(Pid(), slot);
    closeTargetedSpellWindow();
}

TargetedSpellUI::TargetedSpellUI(WindowType windowType, CastSpellInfo *spellInfo, CharacterInput characters, HirelingInput hirelings)
    : GameScreenOverlay(windowType, characters, hirelings), _spellInfo(spellInfo) {
    assert(spellInfo);

    gameTimer->setPaused(true);
    mouse->SetCursorImage("MICON2");
    engine->_statusBar->setEvent(LSTR_SELECT_TARGET);
}

void TargetedSpellUI::escape() {
    auto windows = std::ranges::subrange(std::next(std::ranges::find(lWindowList, this)), lWindowList.end());
    GUIWindow *below = *std::ranges::find_if(windows, &GUIWindow::hasPage);
    if (below != pPrimaryWindow.get()) {
        below->escape();
        return;
    }

    back_to_game();
    closeTargetedSpellWindow(); // Destroys this window.
}

TargetedSpellUI_Hirelings::TargetedSpellUI_Hirelings(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo, CHARACTERS_INACTIVE, HIRELINGS_ACTIVE) {}

bool TargetedSpellUI_Hirelings::hirelingClicked(int slot) {
    pickHireling(slot);
    return true;
}

TargetedSpellUI_Character::TargetedSpellUI_Character(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo, CHARACTERS_ACTIVE) {}

bool TargetedSpellUI_Character::characterClicked(int index) {
    return pickCharacter(index);
}

TargetedSpellUI_Actor::TargetedSpellUI_Actor(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetView(&pickActor);
}

TargetedSpellUI_ActorOrCharacter::TargetedSpellUI_ActorOrCharacter(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo, CHARACTERS_ACTIVE) {
    targetView(&pickActor);
}

bool TargetedSpellUI_ActorOrCharacter::characterClicked(int index) {
    return pickCharacter(index);
}

TargetedSpellUI_Telekinesis::TargetedSpellUI_Telekinesis(CastSpellInfo *spellInfo)
    : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    targetView(&pickTelekinesisTarget);
}

void TargetedSpellUI::targetView(void (*pickTarget)()) {
    _view.setId("CastSpell_View");
    _view.clicked().connect(this, pickTarget);
    world()->addChild(&_view, 0, 0);
}
