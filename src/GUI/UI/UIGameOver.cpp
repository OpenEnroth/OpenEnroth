#include "GUI/UI/UIGameOver.h"

#include "GUI/GUIMessageQueue.h"

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"
#include "Engine/Timer.h"
#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Application/GameOver.h"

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
}

void GUIWindow_GameOver::Update() {
    // The certificate is at the interface scale in the middle of the window, with its text.
    assert(_winnerCert);
    Sizei size = render->uiTransform().size;
    Pointi origin((size.w - _winnerCert->width()) / 2, (size.h - _winnerCert->height()) / 2);
    render->DrawQuad2D(_winnerCert, origin);

    // draw pop up box
    if (_showPopUp) {
        Recti popupRect(origin + Pointi(120, 140), Sizei(400, 100));
        DrawMessageBox(popupRect, fmt::format("{}\n \n{}", sHint, localization->str(LSTR_PRESS_ESCAPE)));
    }
}

GUIWindow_GameOver::~GUIWindow_GameOver() {
    engine->_messageQueue->addMessageCurrentFrame(_releaseEvent, 0, 0);

    current_screen_type = prev_screen_type;
    GameOverNoSound = false;
    gameTimer->setPaused(false);
}

bool GUIWindow_GameOver::toggleAndTestFinished() {
    if (_showPopUp) return true;

    _showPopUp = true;
    return false;
}
