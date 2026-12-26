#include "PopupFilter.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <optional>
#include <utility>

#include "Engine/Party.h"
#include "Engine/Timer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/Popups/Popup.h"
#include "GUI/UI/GameScreen/GameScreen.h"
#include "GUI/Widgets/Gui.h"

#include "Io/Mouse.h"

static constexpr int MOUSE_DISTANCE = 30; // From the mouse to a popup beside or below it.
static constexpr int CORNER_DISTANCE = 5; // From the mouse to the corner of a popup at it.
static constexpr int TOP_DISTANCE = 32; // From the top of the view to a popup beside the mouse.

/**
 * @param root                          Root of the interface.
 * @return                              What popups go over, in art pixels: the middle of the 3D view, or all of the
 *                                      interface when something else than the game screen fills it.
 */
static Recti viewArea(const Widget *root) {
    const Widget *view = gameScreen() && baseScreen() == gameScreen() ? gameScreen()->viewCenter() : root;
    return Recti(root->art().toArt(view->rect().topLeft()), view->artSize());
}

/**
 * @param placement                     Where the popup goes.
 * @param popup                         Size of the popup.
 * @param window                        Size of the interface.
 * @param view                          What popups go over, see `viewArea()`.
 * @param mousePos                      Mouse position.
 * @return                              Top left corner of the popup. A popup that isn't in the interface there is moved
 *                                      into it, see `FloatingLayout`.
 */
static Pointi placePopup(PopupPlacement placement, Sizei popup, Sizei window, const Recti &view, Pointi mousePos) {
    int below = mousePos.y + MOUSE_DISTANCE;
    if (below + popup.h > window.h)
        below = mousePos.y - MOUSE_DISTANCE - popup.h;

    switch (placement) {
    case POPUP_BESIDE_MOUSE: {
        int x = mousePos.x <= window.w / 2 ? mousePos.x + MOUSE_DISTANCE : mousePos.x - MOUSE_DISTANCE - popup.w;
        bool fits = x >= 0 && x + popup.w <= window.w;
        return Pointi(x, fits ? view.y + TOP_DISTANCE : below);
    }
    case POPUP_BELOW_MOUSE:
        return Pointi((window.w - popup.w) / 2, below);
    case POPUP_AT_MOUSE:
        return mousePos + Pointi(CORNER_DISTANCE, CORNER_DISTANCE);
    case POPUP_OVER_VIEW:
        return Pointi(view.center().x - popup.w / 2, std::clamp(mousePos.y - popup.h / 2, view.y, std::max(view.y, view.y + view.h - popup.h)));
    }
    assert(false);
    return Pointi();
}

PopupFilter::PopupFilter(Gui *gui) : PlatformEventFilter({EVENT_MOUSE_BUTTON_PRESS, EVENT_MOUSE_MOVE, EVENT_MOUSE_BUTTON_RELEASE,
                                                          EVENT_WINDOW_DEACTIVATE}), _gui(gui) {
    _page.setTransparentForMouseEvents(true);
    _gui->hoverChanged().connect(this, &PopupFilter::closeStalePopup);
    _gui->updating().connect(this, &PopupFilter::closeStalePopup);
}

PopupFilter::~PopupFilter() = default;

void PopupFilter::show(std::unique_ptr<Popup> popup) {
    closePopup();

    _popup = std::move(popup);
    Pointi mousePos = _gui->root()->art().toArt(mouse->position());
    _page.addChild(_popup.get(), [this, placement = _popup->placement(), mousePos](Sizei popup, Sizei window) {
        return placePopup(placement, popup, window, viewArea(_gui->root()), mousePos);
    });
    _gui->root()->addChild(&_page);
}

void PopupFilter::react(SpeechId speech) {
    if (speech == SPEECH_NONE || _hasReacted || !pParty->hasActiveCharacter())
        return;
    _hasReacted = true;
    pParty->activeCharacter().playReaction(speech);
}

bool PopupFilter::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_RIGHT)
        return false;

    _isHeld = true;
    openPopupAt(event->pos);
    return true;
}

bool PopupFilter::mouseMoveEvent(const PlatformMouseEvent *event) {
    if (_isHeld && !(event->buttons & BUTTON_RIGHT))
        endHold(); // Its release never came.
    if (!_isHeld)
        return false;

    openPopupAt(event->pos);
    return true;
}

bool PopupFilter::mouseReleaseEvent(const PlatformMouseEvent *event) {
    if (_isHeld && event->button != BUTTON_RIGHT)
        return false;

    endHold();
    return false;
}

bool PopupFilter::activationEvent(const PlatformWindowEvent *event) {
    endHold(); // The release goes to another window.
    return false;
}

void PopupFilter::endHold() {
    closePopup();
    _hasReacted = false;
    if (_isHeld && currentScreenType() == SCREEN_GAME && !pGUIWindow_CastTargetedSpell)
        gameTimer->setPaused(false);
    _isHeld = false;
}

std::optional<PopupSubject> PopupFilter::subjectAt(Pointi point) const {
    for (Widget *widget = _gui->hoverWidget(); widget; widget = widget->parent())
        if (auto *source = dynamic_cast<PopupSource *>(widget))
            if (std::optional<PopupSubject> result = source->popupSubjectAt(point))
                return result;
    return std::nullopt;
}

void PopupFilter::openPopupAt(Pointi point) {
    if (currentScreenType() == SCREEN_GAME)
        gameTimer->setPaused(true);

    std::optional<PopupSubject> subject = subjectAt(point);
    if (!subject) {
        closePopup();
    } else if (subject->name != _subjectName) {
        show(subject->open());
        _subjectName = std::move(subject->name);
    }
}

void PopupFilter::closePopup() {
    if (!_popup)
        return;

    _subjectName.clear(); // First, because the removal can tell `closeStalePopup()` about a change of the hover.
    _gui->root()->removeChild(&_page);
    _popup = nullptr;
}

void PopupFilter::closeStalePopup() {
    if (_subjectName.empty())
        return;

    std::optional<PopupSubject> subject = subjectAt(mouse->position());
    if (!subject || subject->name != _subjectName)
        closePopup();
}
