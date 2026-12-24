#include "PopupBox.h"

#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/Popups/PopupBorder.h"

static constexpr int MARGIN = 12; // From the edge of the box to its content.
static constexpr int STONE = 7; // Width of the border's stone.
static constexpr int MIN_HEIGHT = 64; // Vanilla's popups are at least this tall.

PopupBox::PopupBox(PopupPlacement placement) : _placement(placement) {
    layoutBox()->setMargins({MARGIN, MARGIN, MARGIN, MARGIN});
    setMinSize({-1, MIN_HEIGHT});
}

PopupBox::~PopupBox() = default;

Label *PopupBox::makeLabel(GUIFont *font, Color color, std::string text) {
    Label *label = make<Label>();
    label->setFont(font);
    label->setColor(color);
    label->setStacked(true);
    label->setText(std::move(text));
    return label;
}

Label *PopupBox::makeText(GUIFont *font, Color color, std::string text) {
    Label *label = makeLabel(font, color, std::move(text));
    label->setWordWrap(true);
    return label;
}

Label *PopupBox::makeTitle(GUIFont *font, Color color, std::string text) {
    Label *label = makeText(font, color, std::move(text));
    label->setAlignment(LABEL_ALIGN_CENTER);
    return label;
}

void PopupBox::paint(Renderer *renderer) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_POPUP_BOX, rect());
    renderer->flush2D(); // Text is drawn after the quads, so the text under the box goes out before it.
    paintBackground(renderer);
    Sizei size = artSize();
    renderer->SetUIClipRect(art().rect(Recti(STONE, STONE, size.w - 2 * STONE, size.h - 2 * STONE))); // A tall item doesn't fit a small window.
    paintChildren(renderer);
    renderer->flush2D(); // Batched text is clipped when it's drawn.
    renderer->ResetUIClipRect();
}

//----- (004151D9) --------------------------------------------------------
void PopupBox::paintBackground(Renderer *renderer) {
    renderer->SetUIClipRect(rect());
    for (int y = 0; y < artSize().h; y += parchment->height())
        for (int x = 0; x < artSize().w; x += parchment->width())
            renderer->DrawQuad2D(parchment, art().rect(Pointi(x, y), parchment->size()));
    renderer->ResetUIClipRect();
    drawPopupBorder(art(), artSize(), POPUP_BORDER_ALL);
}
