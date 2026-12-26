#include "ViewPanelWidget.h"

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

ViewPanelWidget::ViewPanelWidget() {
    _around.grid()->setRow(0, {.stretch = 1});
    _around.grid()->setColumn(0, {.stretch = 1});
    addChild(&_frame);
    addChild(&_around);
    addChild(&_center, STACK_FIT_CENTER);
}

ViewPanelWidget::~ViewPanelWidget() = default;

void ViewPanelWidget::setBackdrop(std::shared_ptr<GraphicsImage> backdrop) {
    _backdrop = std::move(backdrop);
}

void ViewPanelWidget::paintBackground(Renderer *renderer) {
    if (!hasCenter() || fillsView(rect().size()) || (!_hidesWorld && !_dimsWorld))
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

bool ViewPanelWidget::fillsView(Sizei viewSize) const {
    Sizei size = _center.minSize();
    return hasCenter() && size.w >= viewSize.w && size.h >= viewSize.h;
}
