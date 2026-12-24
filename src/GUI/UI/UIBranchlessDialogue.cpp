#include <cassert>
#include <memory>
#include <optional>

#include "UIBranchlessDialogue.h"

#include "Engine/Engine.h"
#include "Engine/AssetsManager.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/mm7_data.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIStatusBar.h"

#include "Library/Signals/DeferredCalls.h"

static void escapeBranchlessDialogue() {
    back_to_game();
    deferredCalls().clearInput();
    engine->_statusBar->clearEvent();

    releaseBranchlessDialogue();
}

static bool closesDialogue(const WidgetKeyEvent &event) {
    return event.text || event.key == PlatformKey::KEY_SPACE || event.key == PlatformKey::KEY_RETURN || event.matches(INPUT_ACTION_ESCAPE);
}

GUIWindow_BranchlessDialogue::GUIWindow_BranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation)
    : GameScreenOverlay(WINDOW_GREETING_NPC, CHARACTERS_ACTIVE), _continuation(continuation) {
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_BRANCHLESS_NPC_DIALOG;

    if (branchless_dialogue_str.empty())
        branchless_dialogue_str = current_npc_text;
    _panel.setText(branchless_dialogue_str);
    world().addChild(&_panel, 0, 0);
    _clickArea.clicked().connect(this, [this] { escape(); }); // Destroys this window.
    if (opcode == EVENT_PressAnyKey)
        wholeScreen().addChild(&_clickArea, 0, 0);
    setShowsStatusText(false);

    // The dialogue keeps every key from the game screen, except for the one that makes the next character active.
    layer()->setShortcutOverride([](const WidgetKeyEvent &event) { return closesDialogue(event) || !event.matches(INPUT_ACTION_NEXT_CHAR); });
    layer()->setKeyHandler([this](const WidgetKeyEvent &event) {
        if (!closesDialogue(event))
            return false;
        DeferredCallFlags flags = DEFERRED_CALL_INPUT;
        if (!event.matches(INPUT_ACTION_ESCAPE))
            flags |= DEFERRED_CALL_NEXT_FRAME; // TODO(captainurist): drop the frame, and retrace Issue2479.
        defer([this] { escape(); }, flags);
        return true;
    });

    // TODO(Nik-RE-dev): the questions of MM6 and MM8, `EVENT_InputString`, need a text input that starts here, the
    //                   question and the typed text in the status bar, and `textInputFinishedEvent()` to pass the
    //                   answer on to the event before the dialogue closes.
}

GUIWindow_BranchlessDialogue::~GUIWindow_BranchlessDialogue() {
    current_screen_type = prev_screen_type;
}

void GUIWindow_BranchlessDialogue::escape() {
    escapeBranchlessDialogue(); // Destroys this window.
}

void startBranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation) {
    if (!pGUIWindow_BranchlessDialogue) {
        animTimer->setPaused(true);
        gameTimer->setPaused(true);
        pGUIWindow_BranchlessDialogue = std::make_unique<GUIWindow_BranchlessDialogue>(opcode, continuation);
    }
}

void releaseBranchlessDialogue() {
    assert(pGUIWindow_BranchlessDialogue);
    std::optional<EvtContinuation> continuation = pGUIWindow_BranchlessDialogue->continuation();
    pGUIWindow_BranchlessDialogue.reset();
    DialogueEnding();
    current_screen_type = SCREEN_GAME;
    if (continuation)
        runEvent(continuation->context, continuation->step); // Can open another dialogue, so nothing may run after it.
}

