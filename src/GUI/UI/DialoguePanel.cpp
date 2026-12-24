#include "DialoguePanel.h"

#include <array>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/Widgets/FrameArt.h"

static constexpr int TEXT_INDENT = 12; // Vanilla wraps the text in the 3D view, this far from the screen's left.
static constexpr Marginsi TEXT_MARGINS = {TEXT_INDENT - LEGACY_VIEWPORT.x, 0, 7, 0}; // Of the text in the strip.
static constexpr int STRIP_ABOVE_TEXT = 1; // The strip starts this far above the text's lines.

DialoguePanel::DialoguePanel() {
    setBackgroundTransparentForMouseEvents(true);
    _text.setWordWrap(true);
    _text.setColor(colorTable.White);
    _text.setVisible(false);
    grid()->setMargins(TEXT_MARGINS);
    grid()->setRow(0, {.stretch = 1});
    grid()->setColumn(0, {.stretch = 1});
    addChild(&_text, 1, 0);
}

DialoguePanel::~DialoguePanel() = default;

void DialoguePanel::setText(std::string text) {
    if (text.empty()) {
        _text.setVisible(false);
        return;
    }

    GUIFont *font = assets->pFontArrus.get();
    if (font->CalcTextHeight(text, LEGACY_VIEWPORT.w, TEXT_INDENT) + 7 > 344) // Vanilla's strip doesn't fit.
        font = assets->pFontCreate.get();
    _text.setFont(font);
    _text.setText(std::move(text));
    _text.setVisible(true);
}

void DialoguePanel::paintBackground(Renderer *renderer) {
    if (!_text.isVisible())
        return;

    Recti area = rect();
    if (!_leather || _leather->width() != area.w) {
        RgbaImageView leather = ui_leather_mm7->rgba();
        RgbaImageView endcap = _591428_endcap->rgba();
        if (area.w == leather.width()) {
            _leather = GraphicsImage::Create(RgbaImage::copy(leather.pixels().data(), leather.size()));
            _endcap = GraphicsImage::Create(RgbaImage::copy(endcap.pixels().data(), endcap.size()));
        } else {
            int third = leather.width() / 3;
            std::array slices = {cropImage(leather, {0, 0, third, leather.height()}),
                                 cropImage(leather, {third, 0, third, leather.height()}),
                                 cropImage(leather, {2 * third, 0, third, leather.height()})};
            std::array<RgbaImageView, 3> views = {slices[0], slices[1], slices[2]};
            _leather = GraphicsImage::Create(crossfadeTile(views, area.w, 16));
            _endcap = GraphicsImage::Create(mirrorTile(endcap, {area.w, endcap.height()}));
        }
    }

    int top = _text.rect().y - STRIP_ABOVE_TEXT;
    int height = area.y + area.h - top;
    renderer->DrawQuad2D(_leather.get(), Recti(0, 0, area.w, height), Recti(area.x, top, area.w, height));
    renderer->DrawQuad2D(_endcap.get(), {area.x, top - _endcap->height()});
}
