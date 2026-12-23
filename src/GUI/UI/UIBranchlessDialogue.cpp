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

#include "Io/KeyboardInputHandler.h"

#include "Library/Signals/DeferredCalls.h"

static void escapeBranchlessDialogue() {
    back_to_game();
    deferredCalls().clearInput();
    engine->_statusBar->clearEvent();

    releaseBranchlessDialogue();
}

GUIWindow_BranchlessDialogue::GUIWindow_BranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation)
    : GameScreenOverlay(WINDOW_GREETING_NPC, CHARACTERS_ACTIVE), _opcode(opcode), _continuation(continuation) {
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_BRANCHLESS_NPC_DIALOG;

    world().addChild(&_panel, 0, 0);
    _clickArea.clicked().connect(this, [this] { escape(); }); // Destroys this window.
    if (opcode == EVENT_PressAnyKey)
        wholeScreen().addChild(&_clickArea, 0, 0);
    setShowsStatusText(false);
}

GUIWindow_BranchlessDialogue::~GUIWindow_BranchlessDialogue() {
    current_screen_type = prev_screen_type;
}

void GUIWindow_BranchlessDialogue::updateWidgets() {
    if (current_npc_text.length() > 0 && branchless_dialogue_str.empty())
        branchless_dialogue_str = current_npc_text;

    _panel.setText(branchless_dialogue_str);

    // TODO(Nik-RE-dev): this code related to text input in MM6/MM8, revisit
    // this functionality when it's time to support it.
#if 0
    if (pGUIWindow_BranchlessDialogue->opcode() == EVENT_InputString) {
        auto str = fmt::format("{} {}", GameUI_StatusBar_GetInput(), keyboardInputHandler->GetTextInput());
        pGUIWindow_BranchlessDialogue->DrawText(pFontLucida, {13, 357}, colorTable.White, str);
        pGUIWindow_BranchlessDialogue->DrawFlashingInputCursor(pFontLucida->GetLineWidth(str) + 13, 357, pFontLucida);
        return;
    }
#endif
}

void GUIWindow_BranchlessDialogue::escape() {
    escapeBranchlessDialogue(); // Destroys this window.
}

#if 0 // The end of the text input in MM6/MM8, see `updateWidgets()`.
void GUIWindow_BranchlessDialogue::textInputEvent(TextInputResult result) {
    if (result == TEXT_INPUT_CONFIRMED) {
        GameUI_StatusBar_OnInput(keyboardInputHandler->GetTextInput());
    } else {
        GameUI_StatusBar_ClearInputString();
    }
    releaseBranchlessDialogue();
}
#endif

static bool closesDialogue(const WidgetKeyEvent &event) {
    return event.text || event.key == PlatformKey::KEY_SPACE || event.key == PlatformKey::KEY_RETURN || event.matches(INPUT_ACTION_ESCAPE);
}

bool GUIWindow_BranchlessDialogue::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    return closesDialogue(event) || !event.matches(INPUT_ACTION_NEXT_CHAR);
}

bool GUIWindow_BranchlessDialogue::keyPressEvent(const WidgetKeyEvent &event) {
    if (!closesDialogue(event))
        return false;
    DeferredCallFlags flags = DEFERRED_CALL_INPUT;
    if (!event.matches(INPUT_ACTION_ESCAPE))
        flags |= DEFERRED_CALL_NEXT_FRAME; // TODO(captainurist): drop the frame, and retrace Issue2479.
    defer([this] { escape(); }, flags);
    return true;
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

