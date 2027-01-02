#include "LineEdit.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>

#include "GUI/GUIFont.h"

#include "Gui.h"

LineEdit::LineEdit() = default;
LineEdit::~LineEdit() = default;

void LineEdit::startEdit(std::string text) {
    if (!_watchesFocus)
        gui()->focusChanged().connect(this, &LineEdit::focusChanged);
    _watchesFocus = true;
    setText(std::move(text));
    setFocus(); // Before the field shows, because a shown one ends the edit when it hears of an earlier change of the focus.
    setVisible(true);
}

void LineEdit::paint(Renderer *renderer) {
    Label::paint(renderer);
    if (!isFocused() || gui()->time().realtimeMilliseconds() % 1000 <= 500)
        return;
    Sizei area = artSize();
    int x = font()->GetLineWidth(text());
    if (alignment() == LABEL_ALIGN_CENTER) {
        x = (area.w + x) / 2;
    } else if (alignment() == LABEL_ALIGN_RIGHT) {
        x = area.w;
    }
    if (isTruncated())
        x = std::min(x, area.w - font()->GetLineWidth("_"));
    GUIFont::notifyTextDrawn("_");
    font()->drawLine("_", art().translated({x, (area.h - font()->GetHeight()) / 2}), color(), color(), shadowColor());
}

// TODO(captainurist): #unicode use the platform's text input events, this types only on a US keyboard.
static char charForKey(const PlatformKeyEvent *event) {
    PlatformKey key = event->key;
    if (key >= PlatformKey::KEY_DIGIT_0 && key <= PlatformKey::KEY_DIGIT_9)
        return std::to_underlying(key) - std::to_underlying(PlatformKey::KEY_DIGIT_0) + '0';
    if (key >= PlatformKey::KEY_NUMPAD_0 && key <= PlatformKey::KEY_NUMPAD_9 && (event->mods & MOD_NUM))
        return std::to_underlying(key) - std::to_underlying(PlatformKey::KEY_NUMPAD_0) + '0';
    if (key >= PlatformKey::KEY_A && key <= PlatformKey::KEY_Z)
        return std::to_underlying(key) - std::to_underlying(PlatformKey::KEY_A) + (event->mods & MOD_SHIFT ? 'A' : 'a');
    return key == PlatformKey::KEY_SPACE ? ' ' : '\0';
}

static bool isPunctuationKey(PlatformKey key) {
    return key >= PlatformKey::KEY_ADD && key <= PlatformKey::KEY_TILDE;
}

bool LineEdit::keyPressEvent(const PlatformKeyEvent *event) {
    std::string edited = text();
    if (event->key == PlatformKey::KEY_BACKSPACE) {
        if (!edited.empty())
            edited.pop_back();
    } else if (char c = charForKey(event)) {
        if (std::ssize(edited) < _maxLength && (!_digitsOnly || std::isdigit(c)))
            edited.push_back(c);
    } else if (event->key == PlatformKey::KEY_RETURN || gui()->keyLookup()->isNavigationKey(NAVIGATION_SELECT, event->key)) {
        if (!event->isAutoRepeat)
            _accepted.emit(); // Can destroy the widget.
        return true;
    } else if (isPunctuationKey(event->key)) {
        return true;
    } else if (event->key == PlatformKey::KEY_ESCAPE || gui()->keyLookup()->isNavigationKey(NAVIGATION_CANCEL, event->key)) {
        if (!event->isAutoRepeat)
            cancel();
        return true;
    } else {
        return false;
    }
    setText(std::move(edited));
    return true;
}

void LineEdit::focusChanged() {
    if (gui() && isVisible() && !isFocused())
        cancel();
}

void LineEdit::cancel() {
    if (_watchesFocus) {
        _watchesFocus = false;
        gui()->focusChanged().disconnect(this); // A handler of `_cancelled` can take the focus away, which would cancel again.
    }
    _cancelled.emit(); // Can destroy the widget.
}
