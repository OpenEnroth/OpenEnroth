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
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Io/KeyboardActionMapping.h"

static void escapeBranchlessDialogue() {
    back_to_game();
    engine->_statusBar->clearEvent();

    releaseBranchlessDialogue();
}

/**
 * @param event                         A key press.
 * @return                              Whether it closes the dialogue.
 */
static bool closesDialogue(const PlatformKeyEvent *event) {
    bool isNumpadDigit = event->key >= PlatformKey::KEY_NUMPAD_0 && event->key <= PlatformKey::KEY_NUMPAD_9 && (event->mods & MOD_NUM);
    return isNumpadDigit ||
        (event->key >= PlatformKey::KEY_A && event->key <= PlatformKey::KEY_Z) ||
        (event->key >= PlatformKey::KEY_DIGIT_0 && event->key <= PlatformKey::KEY_DIGIT_9) ||
        event->key == PlatformKey::KEY_SPACE || event->key == PlatformKey::KEY_RETURN ||
        keyboardActionMapping->isBound(INPUT_ACTION_ESCAPE, event->key);
}

bool AnyKeyButton::keyPressEvent(const PlatformKeyEvent *event) {
    if (!closesDialogue(event))
        return !keyboardActionMapping->isBound(INPUT_ACTION_NEXT_CHAR, event->key); // Which still makes the next character active.
    click(); // Destroys the button's window.
    return true;
}

GUIWindow_BranchlessDialogue::GUIWindow_BranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation)
    : GameScreenOverlay(WINDOW_GREETING_NPC, CHARACTERS_ACTIVE), _continuation(continuation) {
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_BRANCHLESS_NPC_DIALOG;

    if (branchless_dialogue_str.empty())
        branchless_dialogue_str = current_npc_text;
    _panel.setText(branchless_dialogue_str);
    world()->addChild(&_panel, 0, 0);
    _closeButton.clicked().connect(this, &GUIWindow_BranchlessDialogue::escape); // Destroys this window.
    if (opcode == EVENT_PressAnyKey) {
        gui()->root()->addChild(&_closeButton);
    } else {
        _closeButton.setTransparentForMouseEvents(true);
        world()->addChild(&_closeButton, 0, 0);
    }
    _closeButton.setFocus();
    setShowsStatusText(false);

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

