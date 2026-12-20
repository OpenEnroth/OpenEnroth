#include "PopupBorder.h"

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/UI/UIPopup.h"

void drawPopupBorder(const Recti &area, PopupBorderEdges edges) {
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

void PopupBorder::paint() {
    drawPopupBorder(rect(), _edges);
}
