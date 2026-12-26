#include "HouseMovieWidget.h"

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Media/MediaPlayer.h"

HouseMovieWidget::HouseMovieWidget() {
    setTransparentForMouseEvents(true);
    setFixedSize({460, 344});
}

HouseMovieWidget::~HouseMovieWidget() = default;

void HouseMovieWidget::paint(Renderer *renderer) {
    if (GraphicsImage *frame = pMediaPlayer->houseMovieFrame())
        renderer->DrawPainting(frame, rect());
}
