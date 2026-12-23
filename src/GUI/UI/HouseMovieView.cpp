#include "HouseMovieView.h"

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Media/MediaPlayer.h"

HouseMovieView::HouseMovieView() {
    setTransparentForMouseEvents(true);
    box().setFixedSize({460, 344});
}

HouseMovieView::~HouseMovieView() = default;

GraphicsImage *HouseMovieView::still() const {
    return pMediaPlayer->houseMovieStill().get();
}

void HouseMovieView::paint() {
    if (GraphicsImage *frame = pMediaPlayer->houseMovieFrame())
        render->DrawPainting(frame, render->uiTransform().toPixels(rect()));
}
