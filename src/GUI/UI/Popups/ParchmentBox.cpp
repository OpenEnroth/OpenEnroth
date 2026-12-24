#include "ParchmentBox.h"

#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"

#include "GUI/GUIFont.h"

ParchmentBox::ParchmentBox(PopupPlacement placement) : PopupBox(placement), _text(makeTitle(assets->pFontLucida.get(), colorTable.White, {})) {
    addChild(_text, 0, 0);
}

ParchmentBox::~ParchmentBox() = default;

void ParchmentBox::setText(std::string text, int width) {
    setFixedWidth(width);
    _text->setText(std::move(text));
}

void ParchmentBox::paint(Renderer *renderer) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_MESSAGE_BOX, std::string(_text->text()));
    PopupBox::paint(renderer);
}
