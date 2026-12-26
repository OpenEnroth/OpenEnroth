#include "FullScreenLoadingBar.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/UI/FullScreenImageWidget.h"
#include "GUI/UI/UIPainting.h"

static constexpr Recti SLOT(172, 459, 300, 12); // In the picture's pixels.

FullScreenLoadingBar::FullScreenLoadingBar(const FullScreenImageWidget *picture, std::shared_ptr<GraphicsImage> image, float progress)
    : _picture(picture), _image(std::move(image)), _progress(progress) {
    setTransparentForMouseEvents(true);
}

FullScreenLoadingBar::~FullScreenLoadingBar() = default;

void FullScreenLoadingBar::paint(Renderer *renderer) {
    int width = std::min(_image->width(), static_cast<int>(std::lround(SLOT.w * _progress)));
    if (width == 0)
        return;
    Recti source(0, 0, width, SLOT.h); // Vanilla clips the image to the slot too.
    renderer->DrawPainting(_image, placedPart(_picture->placement(), Recti(SLOT.topLeft(), source.size())), source);
}
