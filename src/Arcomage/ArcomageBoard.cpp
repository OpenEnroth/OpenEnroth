#include "ArcomageBoard.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "Arcomage.h"

#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/Widgets/Gui.h"

#include "Io/KeyboardActionMapping.h"

void ArcomageBoard::paint(Renderer *renderer) {
    ArcomageGame::drawBoard(boardArt());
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

bool ArcomageBoard::mousePressEvent(const PlatformMouseEvent *event) {
    _pressedButtons |= event->button;
    click(event->button);
    return true;
}

bool ArcomageBoard::mouseReleaseEvent(const PlatformMouseEvent *event) {
    _pressedButtons &= ~PlatformMouseButtons(event->button);
    mouseControl = true;
    return true;
}

bool ArcomageBoard::mouseMoveEvent(const PlatformMouseEvent *event) {
    PlatformMouseButtons held = event->buttons & _pressedButtons; // A move clicks again with what's held since a press on the board.
    mouseControl = true;
    pArcomageGame->_mousePos = boardArt().toArt(event->pos);
    if (held & BUTTON_LEFT)
        click(BUTTON_LEFT);
    if (held & BUTTON_RIGHT)
        click(BUTTON_RIGHT); // With both held the play wins, the game takes one input a frame.
    return true;
}

bool ArcomageBoard::keyPressEvent(const PlatformKeyEvent *event) {
    if (event->isAutoRepeat)
        return false;
    std::initializer_list<InputAction> actions = {INPUT_ACTION_ESCAPE, INPUT_ACTION_ARCOMAGE_PLAY_CARD, INPUT_ACTION_ARCOMAGE_DISCARD,
                                                  INPUT_ACTION_ARCOMAGE_LEFT, INPUT_ACTION_ARCOMAGE_RIGHT};
    bool boardKey = std::ranges::any_of(actions, [&](InputAction action) { return keyboardActionMapping->isBound(action, event->key); });
    if (!boardKey && !pArcomageGame->_checkExit)
        return false;
    pressKey(event->key);
    return true;
}

void ArcomageBoard::pressKey(PlatformKey key) {
    // only accept one input a frame
    if (pArcomageGame->_inputTaken)
        return;

    if (keyboardActionMapping->isBound(INPUT_ACTION_ESCAPE, key)) {
        ArcomageGame::escapeGame();
    } else if (pArcomageGame->_checkExit == 1) {
        pArcomageGame->_checkExit = 0; // absorb the keypress and reset the check status
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_ARCOMAGE_PLAY_CARD, key)) {
        mouseControl = false;
        ArcomageGame::playLitCard();
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_ARCOMAGE_DISCARD, key)) {
        mouseControl = false;
        ArcomageGame::discardLitCard();
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_ARCOMAGE_LEFT, key)) {
        mouseControl = false;
        ArcomageGame::selectCardToLeft();
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_ARCOMAGE_RIGHT, key)) {
        mouseControl = false;
        ArcomageGame::selectCardToRight();
    }
}

ArtScale ArcomageBoard::boardArt() const {
    float factor = std::min(static_cast<float>(rect().w) / LEGACY_SCREEN_SIZE.w, static_cast<float>(rect().h) / LEGACY_SCREEN_SIZE.h);
    if (factor > 1.0f)
        factor = std::floor(factor);
    ArtScale result = {Pointi(), factor};
    Sizei size = result.rect(Pointi(), LEGACY_SCREEN_SIZE).size();
    result.origin = rect().topLeft() + Pointi((rect().w - size.w) / 2, (rect().h - size.h) / 2);
    return result;
}
