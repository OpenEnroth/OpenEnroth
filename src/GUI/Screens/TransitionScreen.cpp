#include "TransitionScreen.h"

#include <cassert>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/mm7_data.h"
#include "Engine/Timer.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"

#include "Media/MediaPlayer.h"

TransitionScreen::TransitionScreen(ScreenType screenType) {
    gameTimer->setPaused(true);

    setScreenType(screenType);
}

TransitionScreen::~TransitionScreen() = default;

void TransitionScreen::updateWidgets() {
    viewPanel()->setBackdrop(pMediaPlayer->houseMovieStill());
}

void TransitionScreen::createButtons(std::shared_ptr<GraphicsImage> icon, TransitionIconFrame frame, const std::string &okHint,
                                         const std::string &cancelHint) {
    setColumn(&_column);
    _column.showTablet()->addChild(&_question);
    _question.setPortrait(std::move(icon), frame == TRANSITION_ICON_FRAMED);
    _question.portraitButton()->setEnabled(true);
    _text.setFont(assets->pFontCreate.get());
    _text.setColor(colorTable.White);
    _text.setWordWrap(true);
    _text.setAlignment(LABEL_ALIGN_CENTER);
    _question.content()->addChild(&_text, 0, 0);

    _answers.no()->setHint(cancelHint);
    _column.bottom()->addChild(&_answers, {8, 93});

    // A house movie plays in the middle of the 3D view. Without one, the whole 3D view says yes.
    _viewButton.setId("Transition_View");
    if (pMovie_Track) {
        _viewButton.setFixedSize({460, 344});
        view()->setFixedSize({460, 344});
        viewPanel()->setFrameStyle(VIEW_FRAME_STONE);
        viewPanel()->setHidesWorld(true);
        view()->addChild(&_movie, {0, 0});
        view()->addChild(&_viewButton, {0, 0});
    } else {
        aroundView()->addChild(&_viewButton, 0, 0);
    }

    for (Button *button : {_answers.yes(), _question.portraitButton(), &_viewButton}) {
        button->setHint(okHint);
        button->clicked().connect(this, &TransitionScreen::confirm);
    }
    _answers.no()->clicked().connect(this, &TransitionScreen::escape);
}

void TransitionScreen::setTexts(std::string_view title, std::string_view text) {
    _question.title()->setText(std::string(title));
    _text.setText(std::string(text));
}
