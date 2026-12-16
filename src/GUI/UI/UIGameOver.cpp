#include "GUI/UI/UIGameOver.h"

#include <memory>

#include "GUI/GUIMessageQueue.h"

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"
#include "Engine/Timer.h"
#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/UI/UIPainting.h"

#include "Application/GameOver.h"

static constexpr Pointi BOX_POSITION(120, 140); // On the certificate, in its pixels.
static constexpr int BOX_WIDTH = 400;

GUIWindow_GameOver::GameOverGui::GameOverGui(GUIWindow_GameOver *gameOver) : _gameOver(gameOver) {
    root().addChild(&_gameOver->_box.layoutBox(), 1, 1);
    root().setColumn(2, {.stretch = 1});
    root().setRow(2, {.stretch = 1});
    addWidget(&_gameOver->_box);
}

void GUIWindow_GameOver::GameOverGui::prepareLayout(Sizei size) {
    Pointi position = panelOverPainting(placePainting(_gameOver->_winnerCert->size()), Recti(BOX_POSITION, _gameOver->_box.layoutBox().minSize()));
    root().setColumn(0, {.minSize = position.x, .maxSize = position.x});
    root().setRow(0, {.minSize = position.y, .maxSize = position.y});
}

GUIWindow_GameOver::GUIWindow_GameOver(UIMessageType releaseEvent) : GUIWindow(WINDOW_GAME_OVER, {0, 0}, render->GetRenderDimensions()), _releaseEvent(releaseEvent) {
    gameTimer->setPaused(true);
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_GAMEOVER_WINDOW;
    GameOver_Setup();
    _winnerCert = CreateWinnerCertificate();
    this->sHint = fmt::format(
        "{}\n \n{}\n \n{}",
        localization->str(LSTR_CONGRATULATIONS_ADVENTURER),
        localization->str(LSTR_WE_HOPE_THAT_YOUVE_ENJOYED_PLAYING_MIGHT),
        localization->str(LSTR_THE_MIGHT_AND_MAGIC_VII_DEVELOPMENT_TEAM));
    _box.setText(fmt::format("{}\n \n{}", sHint, localization->str(LSTR_PRESS_ESCAPE)), BOX_WIDTH);
    _box.setVisible(false);
    _gui = std::make_unique<GameOverGui>(this);
}

GUIWindow_GameOver::~GUIWindow_GameOver() {
    engine->_messageQueue->addMessageCurrentFrame(_releaseEvent, 0, 0);

    current_screen_type = prev_screen_type;
    GameOverNoSound = false;
    gameTimer->setPaused(false);
}

void GUIWindow_GameOver::Update() {
    assert(_winnerCert);
    render->DrawPainting(_winnerCert.get(), placePainting(_winnerCert->size()).rect);

    _gui->paint();
}

Gui *GUIWindow_GameOver::gui() {
    return _gui.get();
}

bool GUIWindow_GameOver::toggleAndTestFinished() {
    if (_showPopUp) return true;

    _showPopUp = true;
    _box.setVisible(true);
    return false;
}
