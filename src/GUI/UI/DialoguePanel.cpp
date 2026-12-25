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
    _text.setId("Dialogue_Text");
    _text.setFont(assets->pFontArrus.get());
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
    _text.setVisible(!text.empty());
    _text.setText(std::move(text));
}

void DialoguePanel::placed() {
    Label inArrus;
    inArrus.setFont(assets->pFontArrus.get());
    inArrus.setWordWrap(true);
    inArrus.setText(_text.text());
    bool fits = inArrus.textHeight(artSize().w - TEXT_MARGINS.left - TEXT_MARGINS.right) <= artSize().h;
    _text.setFont(fits ? assets->pFontArrus.get() : assets->pFontCreate.get());
}

void DialoguePanel::paintBackground(Renderer *renderer) {
    if (!_text.isVisible())
        return;

    int width = artSize().w;
    if (!_leather || _leather->width() != width) {
        RgbaImageView leather = ui_leather_mm7->rgba();
        RgbaImageView endcap = _591428_endcap->rgba();
        if (width == leather.width()) {
            _leather = GraphicsImage::Create(RgbaImage::copy(leather.pixels().data(), leather.size()));
            _endcap = GraphicsImage::Create(RgbaImage::copy(endcap.pixels().data(), endcap.size()));
        } else {
            int third = leather.width() / 3;
            std::array slices = {cropImage(leather, {0, 0, third, leather.height()}),
                                 cropImage(leather, {third, 0, third, leather.height()}),
                                 cropImage(leather, {2 * third, 0, third, leather.height()})};
            std::array<RgbaImageView, 3> views = {slices[0], slices[1], slices[2]};
            _leather = GraphicsImage::Create(crossfadeTile(views, width, 16));
            _endcap = GraphicsImage::Create(mirrorTile(endcap, {width, endcap.height()}));
        }
    }

    ArtScale strip = {Pointi(rect().x, _text.rect().y), art().factor};
    strip = strip.translated({0, -STRIP_ABOVE_TEXT});
    Sizei size = strip.coveringSize(Sizei(rect().w, rect().bottomRight().y - strip.origin.y));
    renderer->SetUIClipRect(rect());
    renderer->DrawQuad2D(_leather.get(), Recti(Pointi(), size), strip.rect(Pointi(), size));
    renderer->DrawQuad2D(_endcap.get(), strip.rect(Pointi(0, -_endcap->height()), _endcap->size()));
    renderer->ResetUIClipRect();
}
