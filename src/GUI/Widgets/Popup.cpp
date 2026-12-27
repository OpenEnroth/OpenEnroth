#include "Popup.h"

#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"

#include "InterfaceArt.h"
#include "PopupBorder.h"

static constexpr int MARGIN = 12; // From the edge of the popup to its content.
static constexpr int STONE = 7; // Width of the border's stone.
static constexpr int MIN_HEIGHT = 64; // Vanilla's popups are at least this tall.

Popup::Popup(PopupPlacement placement) : _placement(placement) {
    layout()->setMargins({MARGIN, MARGIN, MARGIN, MARGIN});
    setMinSize({-1, MIN_HEIGHT});
}

Popup::~Popup() = default;

Label *Popup::makeLabel(GUIFont *font, Color color, std::string text) {
    Label *label = make<Label>();
    label->setFont(font);
    label->setColor(color);
    label->setStacked(true);
    label->setText(std::move(text));
    return label;
}

Label *Popup::makeText(GUIFont *font, Color color, std::string text) {
    Label *label = makeLabel(font, color, std::move(text));
    label->setWordWrap(true);
    return label;
}

Label *Popup::makeTitle(GUIFont *font, Color color, std::string text) {
    Label *label = makeText(font, color, std::move(text));
    label->setAlignment(LABEL_ALIGN_CENTER);
    return label;
}

void Popup::paint(Renderer *renderer) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_POPUP_BOX, rect());
    renderer->flush2D(); // Text is drawn after the quads, so the text under the popup goes out before it.
    paintBackground(renderer);
    Sizei size = artSize();
    renderer->pushClipRect(art().rect(Recti(STONE, STONE, size.w - 2 * STONE, size.h - 2 * STONE))); // A tall item doesn't fit a small window.
    paintChildren(renderer);
    renderer->popClipRect();
    renderer->flush2D(); // The popup's text goes out before what's drawn over it, like the cursor.
}

//----- (004151D9) --------------------------------------------------------
void Popup::paintBackground(Renderer *renderer) {
    renderer->pushClipRect(rect());
    for (int y = 0; y < artSize().h; y += parchment->height())
        for (int x = 0; x < artSize().w; x += parchment->width())
            renderer->DrawQuad2D(parchment, art().rect(Pointi(x, y), parchment->size()));
    renderer->popClipRect();
    drawPopupBorder(art(), artSize(), POPUP_BORDER_ALL);
}
