#include "PopupBox.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/PopupBorder.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Io/Mouse.h"

//----- (004151D9) --------------------------------------------------------
static void drawPopupArt(const ArtScale &art, Sizei size) {
    if (!parchment)
        return;

    render->SetUIClipRect(art.rect(Pointi(), size));
    for (int y = 0; y < size.h; y += parchment->height())
        for (int x = 0; x < size.w; x += parchment->width())
            render->DrawQuad2D(parchment, art.rect(Pointi(x, y), parchment->size()));
    render->ResetUIClipRect();
    drawPopupBorder(art, size, POPUP_BORDER_ALL);
}

PopupBox::PopupBox() {
    layoutBox()->setScale(::gui()->scaleFactor()); // A box over a screen isn't in the tree.
    setBackgroundTransparentForMouseEvents(true);
}

PopupBox::~PopupBox() = default;

Label *PopupBox::addText(GUIFont *font, Pointi position, int width, Color color, std::string text) {
    auto label = std::make_unique<Label>();
    label->setFont(font);
    label->setColor(color);
    label->setWordWrap(true);
    label->setFixedWidth(width);
    label->setText(std::move(text));
    return addWidget(std::move(label), position);
}

Label *PopupBox::addTitle(GUIFont *font, Pointi position, int width, Color color, std::string text) {
    Label *label = addText(font, position, width, color, std::move(text));
    label->setAlignment(LABEL_ALIGN_CENTER);
    return label;
}

Picture *PopupBox::addPicture(std::shared_ptr<GraphicsImage> image, Pointi position) {
    return addWidget(std::make_unique<Picture>(std::move(image)), position);
}

void PopupBox::show(Recti area) {
    showAt(placePopup(area));
}

void PopupBox::showAt(Recti area) {
    setFixedSize(area.size());
    layoutBox()->layout(::gui()->root()->art().rect(area));
    paint(render);
}

void PopupBox::paint(Renderer *renderer) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_POPUP_BOX, rect());
    renderer->flush2D(); // Text is drawn after the quads, so the text under the box goes out before it.
    paintBackground(renderer);
    if (_clipped) {
        Sizei size = artSize();
        renderer->SetUIClipRect(art().rect(Recti(12, 12, size.w - 24, size.h - 24)));
    }
    paintChildren(renderer);
    if (_clipped)
        renderer->ResetUIClipRect();
}

void PopupBox::paintBackground(Renderer *renderer) {
    drawPopupArt(art(), artSize());
}

Recti placePopup(Recti area) {
    area.h = std::max(area.h, PopupBox::MIN_HEIGHT);
    const Widget *root = ::gui()->root();
    Pointi screen = root->art().toArt(root->rect().bottomRight());
    Pointi cursor = root->art().toArt(EngineIocContainer::ResolveMouse()->position());
    if (area.x < 0) {
        area.x = 0;
        area.y = cursor.y + 30;
    } else if (area.x + area.w > screen.x) {
        area.x = screen.x - area.w;
        area.y = cursor.y + 30;
    }
    if (area.y < 0) {
        area.y = cursor.y + 30;
    } else if (area.y + area.h > screen.y) {
        area.y = cursor.y - area.h - 30;
    }
    area.x = std::clamp(area.x, 0, std::max(0, screen.x - area.w));
    area.y = std::clamp(area.y, 0, std::max(0, screen.y - 1 - area.h));
    area.h = std::min(area.h, screen.y - 1 - area.y);
    return area;
}
