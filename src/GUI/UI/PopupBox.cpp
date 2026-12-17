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
    label->setSpacedLineStarts(true);
    label->setText(std::move(text));
    return addWidget(std::move(label), position);
}

Label &PopupBox::addTitle(GUIFont *font, Pointi position, int width, Color color, std::string text) {
    Label &label = addText(font, position, width, color, std::move(text));
    label.setAlignment(LABEL_ALIGN_CENTER);
    label.setSpacedLineStarts(false);
    return label;
}

Picture &PopupBox::addPicture(std::shared_ptr<GraphicsImage> image, Pointi position) {
    return addWidget(std::make_unique<Picture>(std::move(image)), position);
}

Recti PopupBox::show(Recti area) {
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
    area.x = std::max(area.x, 0);
    area.y = std::max(area.y, 0);
    area.h = std::min(area.h, screen.h - 1 - area.y);

    setSize(area.size());
    layoutBox().layout(area);
    paint();
    return area;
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
