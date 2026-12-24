#include "HouseMovieView.h"

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Media/MediaPlayer.h"

HouseMovieView::HouseMovieView() {
    setTransparentForMouseEvents(true);
    setFixedSize({460, 344});
}

HouseMovieView::~HouseMovieView() = default;

GraphicsImage *HouseMovieView::still() const {
    return pMediaPlayer->houseMovieStill().get();
}

void HouseMovieView::paint(Renderer *renderer) {
    if (GraphicsImage *frame = pMediaPlayer->houseMovieFrame())
        renderer->DrawPainting(frame, renderer->uiTransform().toPixels(rect()));
}
