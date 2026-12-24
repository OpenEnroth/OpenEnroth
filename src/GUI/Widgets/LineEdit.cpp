#include "LineEdit.h"

#include <cctype>
#include <string>
#include <utility>

#include "Engine/EngineGlobals.h"

#include "GUI/GUIFont.h"

#include "Io/KeyboardActionMapping.h"

#include "Library/Platform/Interface/Platform.h"

LineEdit::LineEdit() = default;
LineEdit::~LineEdit() = default;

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

bool LineEdit::keyPressEvent(const PlatformKeyEvent *event) {
    if (event->key == PlatformKey::KEY_RETURN) {
        if (!event->isAutoRepeat)
            _accepted.emit(); // Can destroy the widget.
        return true;
    }
    if (event->key == PlatformKey::KEY_ESCAPE || event->key == keyboardActionMapping->gamepadKeyFor(INPUT_ACTION_ESCAPE)) {
        if (!event->isAutoRepeat)
            _cancelled.emit(); // Can destroy the widget.
        return true;
    }

    std::string edited = text();
    if (event->key == PlatformKey::KEY_BACKSPACE) {
        if (!edited.empty())
            edited.pop_back();
    } else if (char c = charForKey(event)) {
        if (std::ssize(edited) < _maxLength && (!_digitsOnly || std::isdigit(c)))
            edited.push_back(c);
    } else {
        return false;
    }
    setText(std::move(edited));
    return true;
}

void LineEdit::paint(Renderer *renderer) {
    Label::paint(renderer);
    if (!isFocused() || platform->tickCount() % 1000 <= 500)
        return;
    Recti area = rect();
    int width = font()->GetLineWidth(text());
    int x = area.x;
    if (alignment() == LABEL_ALIGN_CENTER) {
        x += (area.w + width) / 2;
    } else if (alignment() == LABEL_ALIGN_RIGHT) {
        x += area.w;
    } else {
        x += width;
    }
    font()->drawLine("_", {x, area.y + (area.h - font()->GetHeight()) / 2}, color(), color(), shadowColor());
}
