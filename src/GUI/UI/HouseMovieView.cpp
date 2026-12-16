#include "HouseMovieView.h"

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Media/MediaPlayer.h"

HouseMovieView::HouseMovieView() {
    setMouseTransparent(true);
    box().setMinSize({460, 344});
    box().setMaxSize({460, 344});
}

HouseMovieView::~HouseMovieView() = default;

void HouseMovieView::paint() {
    if (GraphicsImage *frame = pMediaPlayer->houseMovieFrame())
        render->DrawPainting(frame, render->uiTransform().toPixels(rect()));
}
