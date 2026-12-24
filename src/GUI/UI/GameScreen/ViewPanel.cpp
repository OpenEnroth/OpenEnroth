#include "ViewPanel.h"

#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

static constexpr Color VIEW_DIMMING(0, 0, 0, 166); // Darkens what the 3D view shows around a panel.
static constexpr float VIEW_BLUR = 10.0f; // Sigma of its blur.

/**
 * @param size                          Size of an image.
 * @param aspect                        Size with the aspect ratio wanted.
 * @return                              Largest part of the image in its middle with that aspect ratio.
 */
static Recti centeredCrop(Sizei size, Sizei aspect) {
    Sizei crop = size;
    if (size.w * aspect.h > size.h * aspect.w) {
        crop.w = size.h * aspect.w / aspect.h;
    } else {
        crop.h = size.w * aspect.h / aspect.w;
    }
    return Recti(Pointi((size.w - crop.w) / 2, (size.h - crop.h) / 2), crop);
}

ViewPanel::ViewPanel() {
    _around.grid()->setRow(0, {.stretch = 1});
    _around.grid()->setColumn(0, {.stretch = 1});
    _frame.setVisible(false);
    addChild(&_frame, STACK_FIT_CENTER);
    addChild(&_around);
    addChild(&_center, STACK_FIT_CENTER);
}

ViewPanel::~ViewPanel() = default;

void ViewPanel::setBackdrop(std::shared_ptr<GraphicsImage> backdrop) {
    _backdrop = std::move(backdrop);
}

void ViewPanel::fit(Sizei viewSize) {
    if (!hasCenter())
        return;
    Sizei size = _center.artSize();
    _frame.fit(_frameStyle, size, viewSize);
    _fillsView = size.w >= viewSize.w && size.h >= viewSize.h;
}

void ViewPanel::paintBackground(Renderer *renderer) {
    if (!hasCenter() || _fillsView || (!_hidesWorld && !_dimsWorld))
        return;

    if (_hidesWorld) {
        if (!_backdrop) {
            renderer->FillRect(rect(), Color(0, 0, 0));
            return;
        }
        renderer->DrawPainting(_backdrop.get(), rect(), centeredCrop(_backdrop->size(), rect().size()));
    }
    renderer->blurRect(rect(), VIEW_BLUR * art().factor);
    renderer->FillRect(rect(), VIEW_DIMMING);
}
