#include <cassert>
#include <memory>
#include <optional>
#include <string>

#include "UIBranchlessDialogue.h"

#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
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
        keyboardActionMapping->isBound(INPUT_ACTION_INTERACT, event->key) || keyboardActionMapping->isBound(INPUT_ACTION_ESCAPE, event->key);
}

bool AnyKeyButton::keyPressEvent(const PlatformKeyEvent *event) {
    if (!closesDialogue(event))
        return false;
    if (!event->isAutoRepeat || keyboardActionMapping->isBound(INPUT_ACTION_ESCAPE, event->key))
        click();
    return true;
}

BranchlessDialogueScreen::BranchlessDialogueScreen(EvtOpcode opcode, std::optional<EvtContinuation> continuation)
    : _continuation(continuation) {
    setScreenType(SCREEN_BRANCHLESS_NPC_DIALOG);

    if (branchless_dialogue_str.empty())
        branchless_dialogue_str = current_npc_text;
    updateWidgets();
    aroundView()->addChild(&_dialogueText, 0, 0);
    _closeButton.clicked().connect(this, &BranchlessDialogueScreen::escape);
    if (opcode == EVENT_PressAnyKey) {
        gui()->root()->addChild(&_closeButton);
    } else {
        _closeButton.setTransparentForMouseEvents(true);
        aroundView()->addChild(&_closeButton, 0, 0);
    }
    _closeButton.setFocus();

    // TODO(Nik-RE-dev): the questions of MM6 and MM8, `EVENT_InputString`, need a `LineEdit` in the status bar after
    //                   the question, which passes the answer on to the event before the dialogue closes.
}

BranchlessDialogueScreen::~BranchlessDialogueScreen() = default;

void BranchlessDialogueScreen::updateWidgets() {
    _dialogueText.setText(branchless_dialogue_str, gameScreen()->viewSlot()->artSize());
}

void BranchlessDialogueScreen::close() {
    InGameScreen::close();
    takeOut(&_closeButton);
}

void BranchlessDialogueScreen::escape() {
    escapeBranchlessDialogue();
}

std::optional<std::string> BranchlessDialogueScreen::statusPrompt() const {
    return std::string();
}

void startBranchlessDialogue(EvtOpcode opcode, std::optional<EvtContinuation> continuation) {
    if (!pGUIWindow_BranchlessDialogue) {
        animTimer->setPaused(true);
        gameTimer->setPaused(true);
        pGUIWindow_BranchlessDialogue = std::make_unique<BranchlessDialogueScreen>(opcode, continuation);
    }
}

void releaseBranchlessDialogue() {
    assert(pGUIWindow_BranchlessDialogue);
    std::optional<EvtContinuation> continuation = pGUIWindow_BranchlessDialogue->continuation();
    pGUIWindow_BranchlessDialogue.reset();
    DialogueEnding();
    if (continuation)
        runEvent(continuation->context, continuation->step); // Can open another dialogue, so nothing may run after it.
}

