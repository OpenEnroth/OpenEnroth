#include "GameBandWidget.h"

#include <algorithm>
#include <array>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"

#include "GUI/GUIFont.h"
#include "GUI/Toolkit/FrameArt.h"

#include "InterfaceArt.h"

static constexpr int PANEL_WIDTH = 468; // Of the panel with the portraits, and of vanilla's band.
static constexpr int LEFT_END_WIDTH = 12; // Of the rim at the band's left end.
static constexpr int RIGHT_END_WIDTH = 16;

static int floorDiv(int a, int b) {
    return a / b - (a % b != 0 && (a < 0) != (b < 0));
}

/**
 * Makes a part of a band without ends that has vanilla's portrait panel in it.
 *
 * @param left                          Left edge of the part, from the left edge of the portrait panel.
 * @param width                         Width of the part.
 * @return                              The part of the band.
 */
static RgbaImage composeBand(int left, int width) {
    RgbaImage base = RgbaImage::copy(game_ui_bottomframe->rgba());
    blendImage(&base, game_ui_statusbar->rgba(), {0, 0});

    // Plain slab from the clean columns between the portraits. The slices repeat after 112 pixels, so a start at a
    // multiple of that puts the same slab under every part.
    int dx = 112 * (std::max(0, -left) / 112 + 1);
    int end = dx + left + width;
    std::array plain = {cropImage(base, {108, 0, 28, 128}), cropImage(base, {223, 0, 26, 128}), cropImage(base, {337, 0, 26, 128})};
    std::array<RgbaImageView, 3> plainViews = {plain[0], plain[1], plain[2]};
    RgbaImage result = crossfadeTile(plainViews, end, 8);

    // Bays where more portraits would be on the 115 pixel pitch, then the portraits themselves.
    std::array bays = {cropImage(base, {99, 0, 44, 128}), cropImage(base, {214, 0, 44, 128}), cropImage(base, {329, 0, 44, 128})};
    for (int k = floorDiv(-(dx + 99), 115) - 1; dx + 99 + 115 * k < end; k++)
        if (k < 0 || k > 2)
            featherPaste(&result, bays[((k % 3) + 3) % 3], {dx + 99 + 115 * k, 0}, 4);
    featherPaste(&result, cropImage(base, {12, 0, 440, 128}), {12 + dx, 0}, 8);

    // The status bar ledge stays where the portraits are and is mirrored outwards from both of its ends.
    RgbaImage ledge = cropImage(base, {10, 0, 448, 23});
    RgbaImage mirrored = mirrorLeftRight(ledge);
    int x0 = dx + 10;
    for (int x = x0, i = 0; x < end; x += ledge.width(), i++)
        pasteImage(&result, i % 2 ? mirrored : ledge, {x, 0});
    for (int x = x0 - ledge.width(), i = 1; x + ledge.width() > 0; x -= ledge.width(), i++)
        pasteImage(&result, i % 2 ? mirrored : ledge, {x, 0});
    return cropImage(result, {dx + left, 0, width, GameBandWidget::HEIGHT});
}

/**
 * @param rect                          Part of vanilla's band with its end.
 * @return                              The end of the band.
 */
static RgbaImage composeBandEnd(const Recti &rect) {
    RgbaImage base = RgbaImage::copy(game_ui_bottomframe->rgba());
    blendImage(&base, game_ui_statusbar->rgba(), {0, 0});
    return cropImage(base, rect);
}

GameBandWidget::GameBandWidget() {
    _status.setFont(assets->pFontLucida.get());
    _status.setAlignment(LABEL_ALIGN_CENTER);
    _status.setFixedWidth(450);
    _panel.setFixedSize({PANEL_WIDTH, HEIGHT});
    _panel.addChild(&_status, {11, 5});
    for (int i = 0; i < _characters.size(); i++)
        _panel.addChild(&_characters[i], CHARACTER_POSITIONS[i]);
    _slot.addChild(&_panel);

    _left.setComposer([](Sizei size) { return composeBand(-size.w, size.w); });
    _center.setComposer([](Sizei size) { return composeBand(0, size.w); });
    _right.setComposer([](Sizei size) { return composeBand(PANEL_WIDTH, size.w); });
    _leftEnd.setComposer([](Sizei size) { return composeBandEnd({0, 0, LEFT_END_WIDTH, HEIGHT}); });
    _leftEnd.setFixedSize({LEFT_END_WIDTH, HEIGHT});
    _rightEnd.setComposer([](Sizei size) { return composeBandEnd({PANEL_WIDTH - RIGHT_END_WIDTH, 0, RIGHT_END_WIDTH, HEIGHT}); });
    _rightEnd.setFixedSize({RIGHT_END_WIDTH, HEIGHT});
    addChild(&_left, 0, 0);
    addChild(&_center, 0, 1);
    addChild(&_right, 0, 2);
    addChild(&_leftEnd, 0, 0, 1, 3);
    addChild(&_rightEnd, 0, 0, 1, 3);
    addChild(&_slot, 0, 1);
    setAlignment(&_leftEnd, CELL_START, CELL_FILL);
    setAlignment(&_rightEnd, CELL_END, CELL_FILL);
    for (int column : {0, 2})
        grid()->setColumnStretch(column, 1);
}

GameBandWidget::~GameBandWidget() = default;

void GameBandWidget::applySkin() {
    for (ComposedImageWidget *picture : {&_left, &_center, &_right, &_leftEnd, &_rightEnd})
        picture->recompose();
}
