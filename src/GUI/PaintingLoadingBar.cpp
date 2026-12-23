#include "PaintingLoadingBar.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/UI/PaintingPicture.h"
#include "GUI/UI/UIPainting.h"

static constexpr Recti SLOT(172, 459, 300, 12); // In the picture's pixels.

PaintingLoadingBar::PaintingLoadingBar(const PaintingPicture *picture, std::shared_ptr<GraphicsImage> image, float progress)
    : _picture(picture), _image(std::move(image)), _progress(progress) {
    setTransparentForMouseEvents(true);
}

PaintingLoadingBar::~PaintingLoadingBar() = default;

void PaintingLoadingBar::paint() {
    int width = std::min(_image->width(), static_cast<int>(std::lround(SLOT.w * _progress)));
    if (width == 0)
        return;
    Recti source(0, 0, width, SLOT.h); // Vanilla clips the image to the slot too.
    render->DrawPainting(_image, paintingPixels(_picture->placement(), Recti(SLOT.topLeft(), source.size())), source);
}
