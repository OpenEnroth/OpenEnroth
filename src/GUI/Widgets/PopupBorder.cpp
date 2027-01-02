#include "PopupBorder.h"

#include <memory>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "InterfaceArt.h"

void drawPopupBorder(const ArtScale &art, Sizei size, PopupBorderEdges edges) {
    auto draw = [&art](const std::shared_ptr<GraphicsImage> &image, Pointi position) {
        render->DrawQuad2D(image, art.rect(position, image->size()));
    };

    int right = size.w - 1 - messagebox_border_right->width(); // A pixel in, as the neutral skin's right edge is a pixel thinner than its left one.
    if (edges == POPUP_BORDER_SIDES) {
        render->pushClipRect(art.rect(Pointi(), size));
        for (int y = 0; y < size.h; y += messagebox_border_left->height()) {
            draw(messagebox_border_left, {0, y});
            draw(messagebox_border_right, {right, y});
        }
        render->popClipRect();
        return;
    }

    int cornerWidth = messagebox_corner_z->width();
    int cornerHeight = messagebox_corner_x->height();
    draw(messagebox_corner_x, {0, 0});
    draw(messagebox_corner_y, {0, size.h - messagebox_corner_y->height()});
    draw(messagebox_corner_z, {size.w - cornerWidth, 0});
    draw(messagebox_corner_w, {size.w - cornerWidth, size.h - messagebox_corner_y->height()}); // This corner's picture is a pixel narrower than the others.

    render->pushClipRect(art.rect(Recti(messagebox_corner_x->width(), 0, size.w - messagebox_corner_x->width() - cornerWidth, size.h)));
    for (int x = messagebox_corner_x->width(); x < size.w - cornerWidth; x += messagebox_border_top->width()) {
        draw(messagebox_border_top, {x, 0});
        draw(messagebox_border_bottom, {x, size.h - messagebox_border_bottom->height()});
    }
    render->popClipRect();
    render->pushClipRect(art.rect(Recti(0, cornerHeight, size.w, size.h - cornerHeight - messagebox_corner_y->height())));
    for (int y = cornerHeight; y < size.h - messagebox_corner_y->height(); y += messagebox_border_left->height()) {
        draw(messagebox_border_left, {0, y});
        draw(messagebox_border_right, {right, y});
    }
    render->popClipRect();
}
