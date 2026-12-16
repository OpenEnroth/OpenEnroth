#include "UIStatusBar.h"

#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"

#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"

#include "GUI/UI/UIGame.h"

const std::string &StatusBar::get() {
    if (_eventStatusExpireTime) {
        return _eventStatusString;
    } else {
        return _statusString;
    }
}

void StatusBar::drawText() {
    const std::string &status = get();
    if (status.length() > 0)
        GUIWindow::DrawText(assets->pFontLucida.get(), { assets->pFontLucida->AlignText_Center(450, status) + 11, 357}, uGameUIFontMain, status, pPrimaryWindow->frameRect, 0, uGameUIFontShadow);
}

void StatusBar::setForced(std::string_view str, Color color) {
    _forced = ForcedText{std::string(str), color};
}

std::optional<StatusBar::ForcedText> StatusBar::takeForced() {
    return std::exchange(_forced, std::nullopt);
}

void StatusBar::clearForced() {
    _forced.reset();
}

void StatusBar::update() {
    // Was also checking that event timer is not stopped
    if (_eventStatusExpireTime && platform->tickCount() >= _eventStatusExpireTime)
        _eventStatusExpireTime = 0;
}

void StatusBar::setPermanent(std::string_view str) {
    if (str.length() > 0 && _eventStatusExpireTime == 0)
        _statusString = str;
}

void StatusBar::clearPermanent() {
    _statusString.clear();
}

void StatusBar::clearAll() {
    _statusString.clear();
    clearEvent();
    clearForced();
}

void StatusBar::setEvent(std::string_view str) {
    _eventStatusString = str;
    _eventStatusExpireTime = platform->tickCount() + EVENT_DURATION;
}

void StatusBar::setEventShort(std::string_view str) {
    _eventStatusString = str;
    _eventStatusExpireTime = platform->tickCount() + EVENT_DURATION_SHORT;
}

void StatusBar::clearEvent() {
    _eventStatusExpireTime = 0;
}

void StatusBar::nothingHere() {
    if (_eventStatusExpireTime == 0)
        setEvent(LSTR_NOTHING_HERE);
}
