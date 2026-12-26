#include "ViewFrameWidget.h"

#include <cassert>
#include <memory>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/Widgets/FrameArt.h"

static constexpr int STONE_FRAME_WIDTH = 7; // See `drawPopupBorder()`.
static constexpr int CHAIN_FRAME_WIDTH = 10; // Width of the chain around Town Portal's map.

static int viewFrameWidth(ViewFrameStyle style) {
    assert(style != VIEW_FRAME_NONE);
    return style == VIEW_FRAME_CHAIN ? CHAIN_FRAME_WIDTH : STONE_FRAME_WIDTH;
}

bool viewFrameFits(ViewFrameStyle style, Sizei panelSize, const Widget *view) {
    return style != VIEW_FRAME_NONE && view->art().edge(panelSize.w + 2 * viewFrameWidth(style)) <= view->rect().w;
}

/**
 * @param size                          Size of the border's outside.
 * @param edges                         Which of its edges to make.
 * @return                              The gold chain around Town Portal's map grown to the size: its corners as they
 *                                      are, and its edges cut between them and mirrored to length. The inside is
 *                                      transparent.
 */
static RgbaImage composeChainFrame(Sizei size, PopupBorderEdges edges) {
    RgbaImageView art = assets->getIcon("townport")->rgba();
    int b = CHAIN_FRAME_WIDTH;
    int w = art.width();
    int h = art.height();
    RgbaImage result = RgbaImage::solid(Color(0, 0, 0, 0), size);
    int top = edges == POPUP_BORDER_ALL ? b : 0;
    pasteImage(&result, mirrorTile(cropImage(art, Recti(0, b, b, h - 2 * b)), Sizei(b, size.h - 2 * top)), Pointi(0, top));
    pasteImage(&result, mirrorTile(cropImage(art, Recti(w - b, b, b, h - 2 * b)), Sizei(b, size.h - 2 * top)), Pointi(size.w - b, top));
    if (edges == POPUP_BORDER_SIDES)
        return result;
    pasteImage(&result, mirrorTile(cropImage(art, Recti(b, 0, w - 2 * b, b)), Sizei(size.w - 2 * b, b)), Pointi(b, 0));
    pasteImage(&result, mirrorTile(cropImage(art, Recti(b, h - b, w - 2 * b, b)), Sizei(size.w - 2 * b, b)), Pointi(b, size.h - b));
    pasteImage(&result, cropImage(art, Recti(0, 0, b, b)), Pointi(0, 0));
    pasteImage(&result, cropImage(art, Recti(w - b, 0, b, b)), Pointi(size.w - b, 0));
    pasteImage(&result, cropImage(art, Recti(0, h - b, b, b)), Pointi(0, size.h - b));
    pasteImage(&result, cropImage(art, Recti(w - b, h - b, b, b)), Pointi(size.w - b, size.h - b));
    return result;
}

ViewFrameWidget::ViewFrameWidget(const Widget *panel) : _panel(panel) {
    setTransparentForMouseEvents(true);
}

ViewFrameWidget::~ViewFrameWidget() = default;

void ViewFrameWidget::paint(Renderer *renderer) {
    Sizei panelSize = _panel->artSize();
    if (panelSize == Sizei() || !viewFrameFits(_style, panelSize, this))
        return;

    int width = viewFrameWidth(_style);
    Sizei size(panelSize.w + 2 * width, panelSize.h + 2 * width);
    ArtScale border = _panel->art().translated({-width, -width});
    PopupBorderEdges edges = art().edge(size.h) <= rect().h ? POPUP_BORDER_ALL : POPUP_BORDER_SIDES;
    if (edges == POPUP_BORDER_SIDES) {
        size.h = artSize().h;
        border.origin.y = rect().y;
    }

    if (_style == VIEW_FRAME_STONE) {
        drawPopupBorder(border, size, edges);
        return;
    }
    if (!_chain || _chain->size() != size || _chainEdges != edges) {
        _chain = GraphicsImage::Create(composeChainFrame(size, edges));
        _chainEdges = edges;
    }
    renderer->DrawQuad2D(_chain, border.rect(Pointi(), size));
}
