#include "UISpell.h"

#include <algorithm>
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

#include "GUI/UI/GameScreen/CharacterSlot.h"
#include "GUI/UI/UIStatusBar.h"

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

static void pickCharacter(int index) {
    spellTargetPicked(Pid(), index);
    closeTargetedSpellWindow();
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

TargetedSpellUI::TargetedSpellUI(WindowType windowType, CastSpellInfo *spellInfo) :
    GameScreenOverlay(windowType), _spellInfo(spellInfo) {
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
    closeTargetedSpellWindow();
}

GUIWindow_SpellTarget::GUIWindow_SpellTarget(CastSpellInfo *spellInfo) : TargetedSpellUI(WINDOW_CAST_SPELL, spellInfo) {
    gameScreen()->bandSlot()->setModal(band(), true);

    SpellCastFlags flags = spellInfo->flags;
    if (flags & (ON_CAST_TargetedActor | ON_CAST_TargetedActorOrCharacter))
        targetView(&pickActor);
    if (flags & ON_CAST_TargetedTelekinesis)
        targetView(&pickTelekinesisTarget);
    if (flags & (ON_CAST_TargetedCharacter | ON_CAST_TargetedActorOrCharacter))
        targetCharacters();
    if (flags & ON_CAST_TargetedHireling)
        targetHirelings();
}

GUIWindow_SpellTarget::~GUIWindow_SpellTarget() = default;

void GUIWindow_SpellTarget::prepareLayout(Sizei viewSize, int columnHeight) {
    TargetedSpellUI::prepareLayout(viewSize, columnHeight);
    int minimapHeight = gameScreen()->minimapHeight();
    _info.grid()->setRow(0, {.minSize = minimapHeight, .maxSize = minimapHeight});
}

void GUIWindow_SpellTarget::targetView(void (*pickTarget)()) {
    _view.setId("CastSpell_View");
    _view.clicked().connect(this, pickTarget);
    world()->addChild(&_view, 0, 0);
}

void GUIWindow_SpellTarget::targetCharacters() {
    for (int i = 0; i < _characters.size(); i++) {
        _characters[i].clicked().connect(this, [i] { pickCharacter(i); });
        band()->addChild(&_characters[i], CHARACTER_SLOT_POSITIONS[i] + CHARACTER_PORTRAIT_OFFSET);
    }
}

void GUIWindow_SpellTarget::targetHirelings() {
    _hirelings.applySkin();
    for (int i = 0; i < 2; i++)
        _hirelings.portrait(i)->clicked().connect(this, [i] { pickHireling(i); });
    _infoPanel.setFixedSize({172, 184});
    _infoPanel.addChild(&_hirelings, HIRELINGS_POSITION);
    _info.addChild(&_infoPanel, 1, 0);
    columnPage()->addChild(&_info, 0, 0);
}
