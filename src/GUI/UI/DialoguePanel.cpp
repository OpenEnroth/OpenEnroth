#include "DialoguePanel.h"

#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouses.h"

static constexpr int TEXT_INDENT = 12; // Vanilla wraps the text in the 3D view, this far from the screen's left.

DialoguePanel::DialoguePanel() {
    setMouseTransparent(true);
    setSize({460, 344});
    _text.setWordWrap(true);
    _text.setFixedWidth(LEGACY_VIEWPORT.w - TEXT_INDENT);
    _text.setColor(colorTable.White);
    addChild(&_text, {TEXT_INDENT - LEGACY_VIEWPORT.x, 0});
    _text.setVisible(false);
}

DialoguePanel::~DialoguePanel() = default;

void DialoguePanel::setText(std::string text) {
    if (text.empty()) {
        _height = 0;
        _text.setVisible(false);
        return;
    }

    GUIFont *font = assets->pFontArrus.get();
    int height = font->CalcTextHeight(text, LEGACY_VIEWPORT.w, TEXT_INDENT) + 7;
    if (344 - height < 0) {
        font = assets->pFontCreate.get();
        height = font->CalcTextHeight(text, LEGACY_VIEWPORT.w, TEXT_INDENT) + 7;
    }
    _height = height;
    _text.setFont(font);
    _text.setText(std::move(text));
    _text.setVisible(true);
    moveChild(&_text, {TEXT_INDENT - LEGACY_VIEWPORT.x, 346 - height});
}

void DialoguePanel::paintBackground() {
    if (_height == 0)
        return;
    Pointi origin = rect().topLeft();
    int width = ui_leather_mm7->width();
    render->DrawQuad2D(ui_leather_mm7, Recti(0, 0, width, _height), Recti(origin + Pointi(0, 344 - _height), Sizei(width, _height)));
    render->DrawQuad2D(_591428_endcap, origin + Pointi(0, 339 - _height));
}
