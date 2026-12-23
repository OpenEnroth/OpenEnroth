#include "ArcomageBoard.h"

#include <algorithm>
#include <initializer_list>

#include "Arcomage.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Renderer/UiTransform.h"

#include "Library/Signals/DeferredCalls.h"

ArcomageBoard::ArcomageBoard() {
    setMouseTracking(true);
}

void ArcomageBoard::paint() {
    ScopedUiTranslation translation(boardOrigin());
    ArcomageGame::drawBoard();
}

void ArcomageBoard::click(PlatformMouseButton button) {
    mouseControl = true;
    // only accept one input a frame
    if (pArcomageGame->_inputTaken)
        return;
    pArcomageGame->_checkExit = 0;
    if (button == BUTTON_RIGHT) {
        ArcomageGame::discardLitCard();
    } else {
        ArcomageGame::playLitCard();
    }
}

bool ArcomageBoard::mousePressEvent(const WidgetMouseEvent &event) {
    _pressedButtons = event.buttons;
    defer([button = event.button] { click(button); }, DEFERRED_CALL_INPUT);
    return true;
}

void ArcomageBoard::mouseReleaseEvent(const WidgetMouseEvent &event) {
    _pressedButtons = event.buttons;
    defer([] { mouseControl = true; }, DEFERRED_CALL_INPUT);
}

void ArcomageBoard::mouseMoveEvent(const WidgetMouseEvent &event) {
    PlatformMouseButtons held = event.buttons & _pressedButtons; // A move clicks again with what's held since a press on the board.
    defer([position = event.position - boardOrigin(), held] {
        mouseControl = true;
        pArcomageGame->_mousePos = position;
        if (held & BUTTON_LEFT)
            click(BUTTON_LEFT);
        if (held & BUTTON_RIGHT)
            click(BUTTON_RIGHT); // With both held the play wins, the game takes one input a frame.
    }, DEFERRED_CALL_INPUT);
}

bool ArcomageBoard::keyPressEvent(const WidgetKeyEvent &event) {
    if (event.isAutoRepeat)
        return false;
    std::initializer_list<InputAction> actions = {INPUT_ACTION_ESCAPE, INPUT_ACTION_ARCOMAGE_PLAY_CARD, INPUT_ACTION_ARCOMAGE_DISCARD,
                                                  INPUT_ACTION_ARCOMAGE_LEFT, INPUT_ACTION_ARCOMAGE_RIGHT};
    bool boardKey = std::ranges::any_of(actions, [&](InputAction action) { return event.matches(action); });
    if (!boardKey && !pArcomageGame->_checkExit)
        return false;
    defer([event] { pressKey(event); }, DEFERRED_CALL_INPUT);
    return true;
}

void ArcomageBoard::pressKey(const WidgetKeyEvent &event) {
    // only accept one input a frame
    if (pArcomageGame->_inputTaken)
        return;

    if (event.matches(INPUT_ACTION_ESCAPE)) {
        ArcomageGame::escapeGame();
    } else if (pArcomageGame->_checkExit == 1) {
        pArcomageGame->_checkExit = 0; // absorb the keypress and reset the check status
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_PLAY_CARD)) {
        mouseControl = false;
        ArcomageGame::playLitCard();
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_DISCARD)) {
        mouseControl = false;
        ArcomageGame::discardLitCard();
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_LEFT)) {
        mouseControl = false;
        ArcomageGame::selectCardToLeft();
    } else if (event.matches(INPUT_ACTION_ARCOMAGE_RIGHT)) {
        mouseControl = false;
        ArcomageGame::selectCardToRight();
    }
}

Pointi ArcomageBoard::boardOrigin() const {
    return rect().topLeft() + legacyUiOffset(rect().size());
}
