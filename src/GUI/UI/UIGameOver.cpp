#include "GUI/UI/UIGameOver.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/UIPainting.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/UiPresentation.h"

#include "Media/Audio/AudioPlayer.h"

#include "Application/GameOver.h"

#include "Library/Image/Pcx.h"

static constexpr Pointi TEXT_POSITION(84, 60); // On the certificate, in its pixels. The text is centered on the art's axis at x 318.5.
static constexpr Pointi BOX_POSITION(120, 140); // On the certificate, in its pixels.
static constexpr int BOX_WIDTH = 400;

static void returnToHarmondale() {
    pAudioPlayer->stopSounds();
    autoSave();

    pParty->pos = Vec3f(-17331, 12547, 465); // respawn point in Harmondale
    pParty->velocity = Vec3f();
    pParty->_viewYaw = 0;
    pParty->uFallStartZ = pParty->pos.z;
    pParty->_viewPitch = 0;

    engine->_pendingTransition = MapDestination(MAP_HARMONDALE, PartyPlacement(pParty->pos, pParty->_viewYaw, pParty->_viewPitch, 0));
    PrepareWorld(1);
    Actor::InitializeActors();

    for (Character &character : pParty->pCharacters)
        character.playEmotion(PORTRAIT_WIDE_SMILE, 0_ticks);
}

GUIWindow_GameOver::GUIWindow_GameOver() :
    GUIWindow(WINDOW_GAME_OVER) {
    showAsRootPage();
    takeEscape();
    gameTimer->setPaused(true);
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_GAMEOVER_WINDOW;
    GameOver_Setup();
    _art = assets->getIcon("winbg.pcx");
    saveCertificate();

    _box.setText(fmt::format(
        "{}\n \n{}\n \n{}\n \n{}",
        localization->str(LSTR_CONGRATULATIONS_ADVENTURER),
        localization->str(LSTR_WE_HOPE_THAT_YOUVE_ENJOYED_PLAYING_MIGHT),
        localization->str(LSTR_THE_MIGHT_AND_MAGIC_VII_DEVELOPMENT_TEAM),
        localization->str(LSTR_PRESS_ESCAPE)), BOX_WIDTH);
    _box.setVisible(false);
    _canvas.addChild(&_text, {0, 0});
    _canvas.addChild(&_box, {0, 0});
    _advanceButton.clicked().connect(this, &GUIWindow_GameOver::advance);

    page()->addChild(&_canvas, 0, 0);
    page()->addChild(&_advanceButton, 0, 0);
    gui()->aboutToLayOut().connect(this, [this](Sizei size) {
        _canvas.setFixedSize(size);
        _canvas.moveChild(&_text, panelOverPainting(size, _art->size(), Recti(TEXT_POSITION, _text.artSize())));
        _canvas.moveChild(&_box, panelOverPainting(size, _art->size(), Recti(BOX_POSITION, _box.artSize())));
    });
}

GUIWindow_GameOver::~GUIWindow_GameOver() {
    assets->evict(std::move(_art));
}

void GUIWindow_GameOver::close() {
    GUIWindow::close();
    current_screen_type = prev_screen_type;
    GameOverNoSound = false;
    gameTimer->setPaused(false);
}

void GUIWindow_GameOver::paint(Renderer *renderer) {
    renderer->DrawPainting(_art.get(), placePainting(page()->rect(), _art->size()).rect);
}

void GUIWindow_GameOver::escape() {
    back_to_game();
    advance();
}

void GUIWindow_GameOver::advance() {
    if (!_showPopUp) {
        _showPopUp = true;
        _box.setVisible(true);
        return;
    }
    pGameOverWindow = nullptr;
    returnToHarmondale();
}

void GUIWindow_GameOver::saveCertificate() {
    Sizei window = render->GetPresentDimensions();
    ArtScale art; // MM7_Win.Pcx has the art as it is, so it's drawn that way, or smaller in a window too small for that.
    art.factor = std::min({1.0f, static_cast<float>(window.w) / LEGACY_SCREEN_SIZE.w, static_cast<float>(window.h) / LEGACY_SCREEN_SIZE.h});
    render->BeginScene2D();
    render->DrawQuad2D(_art, art.rect(Pointi(), LEGACY_SCREEN_SIZE));
    _text.layoutBox()->setScale(art.factor);
    _text.layoutBox()->layout(Recti(art.point(TEXT_POSITION), _text.minSize()));
    _text.paint(render);
    render->flush2D();

    RgbaImage screenshot = render->MakeFullScreenshot();
    RgbaImage pixels = RgbaImage::uninitialized(LEGACY_SCREEN_SIZE);
    for (int y = 0; y < pixels.height(); y++) {
        for (int x = 0; x < pixels.width(); x++) {
            Pointi pixel = art.point({x, y});
            pixels[y][x] = screenshot[std::min(pixel.y, screenshot.height() - 1)][std::min(pixel.x, screenshot.width() - 1)];
        }
    }
    ufs->write("MM7_Win.Pcx", pcx::encode(pixels));
}
