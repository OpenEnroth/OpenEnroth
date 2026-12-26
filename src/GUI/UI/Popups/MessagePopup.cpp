#include "MessagePopup.h"

#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"

#include "GUI/GUIFont.h"

MessagePopup::MessagePopup(PopupPlacement placement) : Popup(placement), _text(makeTitle(assets->pFontLucida.get(), colorTable.White, {})) {
    addChild(_text, 0, 0);
}

MessagePopup::~MessagePopup() = default;

void MessagePopup::setText(std::string text, int width) {
    setFixedWidth(width);
    _text->setText(std::move(text));
}

void MessagePopup::paint(Renderer *renderer) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_MESSAGE_BOX, std::string(_text->text()));
    Popup::paint(renderer);
}
