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
#include "GUI/UI/UIPopup.h"

#include "Io/Mouse.h"

static void drawPopupBorder(const Recti &area, PopupBorderEdges edges) {
    int right = area.x + area.w - 1; // The right edge's stone is a unit thinner, it ends a unit in to look as thick.
    if (edges == POPUP_BORDER_SIDES) {
        render->SetUIClipRect(area);
        for (int y = area.y; y < area.y + area.h; y += messagebox_border_left->height()) {
            render->DrawQuad2D(messagebox_border_left, {area.x, y});
            render->DrawQuad2D(messagebox_border_right, {right - messagebox_border_right->width(), y});
        }
        render->ResetUIClipRect();
        return;
    }

    int cornerWidth = messagebox_corner_z->width();
    int cornerHeight = messagebox_corner_x->height();
    render->DrawQuad2D(messagebox_corner_x, area.topLeft());
    render->DrawQuad2D(messagebox_corner_y, {area.x, area.y + area.h - messagebox_corner_y->height()});
    render->DrawQuad2D(messagebox_corner_z, {area.x + area.w - cornerWidth, area.y});
    render->DrawQuad2D(messagebox_corner_w, {area.x + area.w - cornerWidth, area.y + area.h - messagebox_corner_y->height()}); // A unit narrower, so a unit in.

    render->SetUIClipRect(Recti(area.x + messagebox_corner_x->width(), area.y, area.w - messagebox_corner_x->width() - cornerWidth, area.h));
    for (int x = area.x + messagebox_corner_x->width(); x < area.x + area.w - cornerWidth; x += messagebox_border_top->width()) {
        render->DrawQuad2D(messagebox_border_top, {x, area.y});
        render->DrawQuad2D(messagebox_border_bottom, {x, area.y + area.h - messagebox_border_bottom->height()});
    }
    render->SetUIClipRect(Recti(area.x, area.y + cornerHeight, area.w, area.h - cornerHeight - messagebox_corner_y->height()));
    for (int y = area.y + cornerHeight; y < area.y + area.h - messagebox_corner_y->height(); y += messagebox_border_left->height()) {
        render->DrawQuad2D(messagebox_border_left, {area.x, y});
        render->DrawQuad2D(messagebox_border_right, {right - messagebox_border_right->width(), y});
    }
    render->ResetUIClipRect();
}

//----- (004151D9) --------------------------------------------------------
static void drawPopupArt(const Recti &area) {
    if (!parchment)
        return;

    render->SetUIClipRect(area);
    for (int y = area.y; y < area.y + area.h; y += parchment->height())
        for (int x = area.x; x < area.x + area.w; x += parchment->width())
            render->DrawQuad2D(parchment, {x, y});
    render->ResetUIClipRect();
    drawPopupBorder(area, POPUP_BORDER_ALL);
}

PopupBox::PopupBox() {
    setMouseTransparent(true);
}

PopupBox::~PopupBox() = default;

Label &PopupBox::addText(GUIFont *font, Pointi position, int width, Color color, std::string text) {
    auto label = std::make_unique<Label>();
    label->setFont(font);
    label->setColor(color);
    label->setWordWrap(true);
    label->setFixedWidth(width);
    label->setText(std::move(text));
    return addWidget(std::move(label), position);
}

Label &PopupBox::addTitle(GUIFont *font, Pointi position, int width, Color color, std::string text) {
    Label &label = addText(font, position, width, color, std::move(text));
    label.setAlignment(LABEL_ALIGN_CENTER);
    return label;
}

Picture &PopupBox::addPicture(std::shared_ptr<GraphicsImage> image, Pointi position) {
    return addWidget(std::make_unique<Picture>(std::move(image)), position);
}

void PopupBox::show(Recti area) {
    showAt(placePopup(area));
}

void PopupBox::showAt(Recti area) {
    setSize(area.size());
    layoutBox().layout(area);
    paint();
}

void PopupBox::paint() {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_POPUP_BOX, rect());
    render->flush2D(); // Text is drawn after the quads, so the text under the box goes out before it.
    paintBackground();
    if (_clipped) {
        Recti area = rect();
        render->SetUIClipRect(Recti(area.x + 12, area.y + 12, area.w - 24, area.h - 24));
    }
    paintChildren();
    if (_clipped)
        render->ResetUIClipRect();
}

void PopupBox::paintBackground() {
    Recti area = rect();
    drawPopupArt(area);
}

Recti placePopup(Recti area) {
    area.h = std::max(area.h, PopupBox::MIN_HEIGHT);
    Sizei screen = render->GetRenderDimensions();
    Pointi cursor = EngineIocContainer::ResolveMouse()->position();
    if (area.x < 0) {
        area.x = 0;
        area.y = cursor.y + 30;
    } else if (area.x + area.w > screen.w) {
        area.x = screen.w - area.w;
        area.y = cursor.y + 30;
    }
    if (area.y < 0) {
        area.y = cursor.y + 30;
    } else if (area.y + area.h > screen.h) {
        area.y = cursor.y - area.h - 30;
    }
    area.x = std::clamp(area.x, 0, std::max(0, screen.w - area.w));
    area.y = std::clamp(area.y, 0, std::max(0, screen.h - 1 - area.h)); // The mouse can be below a letterboxed interface.
    area.h = std::min(area.h, screen.h - 1 - area.y);
    return area;
}

void PopupBorder::paint() {
    drawPopupBorder(rect(), _edges);
}
