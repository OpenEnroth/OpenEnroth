#include "ArcomageWidget.h"

#include <algorithm>
#include <initializer_list>

#include "Arcomage.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/Toolkit/Gui.h"

#include "Io/KeyboardActionMapping.h"

void ArcomageWidget::paint(Renderer *renderer) {
    ArcomageGame::drawBoard(boardArt());
}

void ArcomageWidget::click(PlatformMouseButton button) {
    pArcomageGame->_checkExit = 0;
    if (button == BUTTON_RIGHT) {
        ArcomageGame::discardLitCard();
    } else {
        ArcomageGame::playLitCard();
    }
}

bool ArcomageWidget::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_LEFT && event->button != BUTTON_RIGHT)
        return false;
    ArcomageGame::moveMouse(boardArt().toArt(event->pos));
    click(event->button);
    return true;
}

bool ArcomageWidget::mouseReleaseEvent(const PlatformMouseEvent *event) {
    ArcomageGame::moveMouse(boardArt().toArt(event->pos));
    return true;
}

bool ArcomageWidget::mouseMoveEvent(const PlatformMouseEvent *event) {
    ArcomageGame::moveMouse(boardArt().toArt(event->pos));
    return true;
}

bool ArcomageWidget::keyPressEvent(const PlatformKeyEvent *event) {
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

void ArcomageWidget::pressKey(PlatformKey key) {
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

ArtScale ArcomageWidget::boardArt() const {
    ArtScale result = art();
    Sizei size = result.rect(Pointi(), LEGACY_SCREEN_SIZE).size();
    result.origin = result.origin + Pointi((rect().w - size.w) / 2, (rect().h - size.h) / 2);
    return result;
}
