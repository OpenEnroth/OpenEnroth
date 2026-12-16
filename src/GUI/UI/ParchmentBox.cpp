#include "ParchmentBox.h"

#include <algorithm>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UIPopup.h"

static constexpr int TEXT_INSET = 14; // The text keeps this far from the border on either side.

ParchmentBox::ParchmentBox() {
    setMouseTransparent(true);
    _text.setColor(colorTable.White);
    _text.setWordWrap(true);
    _text.setAlignment(LABEL_ALIGN_CENTER);
    addChild(&_text, {TEXT_INSET, 0});
}

ParchmentBox::~ParchmentBox() = default;

void ParchmentBox::setText(std::string text, int width) {
    GUIFont *font = assets->pFontLucida.get();
    int textWidth = width - 2 * TEXT_INSET;
    int textHeight = font->CalcTextHeight(text, textWidth, 0);
    int height = std::max(64, textHeight + 24);
    setSize({width, height});
    _text.setFont(font);
    _text.setFixedWidth(textWidth);
    _text.setText(std::move(text));
    moveChild(&_text, {TEXT_INSET, (height - textHeight) / 2});
}

void ParchmentBox::paint() {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_MESSAGE_BOX, std::string(_text.text()));
    render->DrawTwodVerts(); // Text is drawn after the quads, so the text under the box goes out before it.
    render->EndTextNew();
    CanvasPanel::paint();
}

void ParchmentBox::paintBackground() {
    Recti area = rect();
    DrawPopupWindow(area.x, area.y, area.w, area.h);
}
