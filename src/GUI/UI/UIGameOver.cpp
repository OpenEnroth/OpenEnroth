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
#include "Engine/Commands.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/UIPainting.h"

#include "Media/Audio/AudioPlayer.h"

#include "Application/GameOver.h"

#include "Library/Image/Pcx.h"
#include "Library/Signals/DeferredCalls.h"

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

    uGameState = GAME_STATE_PLAYING;

    for (Character &character : pParty->pCharacters)
        character.playEmotion(PORTRAIT_WIDE_SMILE, 0_ticks);
}

static void advanceGameOver() {
    if (pGameOverWindow->advance())
        pGameOverWindow = nullptr;
}

static void escapeGameOver() {
    back_to_game();
    deferredCalls().clearInput();
    advanceGameOver();
}

GUIWindow_GameOver::GameOverGui::GameOverGui(GUIWindow_GameOver *gameOver) : _gameOver(gameOver) {
    addWindow(gameOver);
    root().addChild(&_gameOver->_canvas.layoutBox(), 0, 0);
    root().addChild(&_gameOver->_advanceButton.box(), 0, 0);
    addWidget(&_gameOver->_canvas, gameOver);
    addWidget(&_gameOver->_advanceButton, gameOver);
}

void GUIWindow_GameOver::GameOverGui::prepareLayout(Sizei size) {
    PaintingPlacement placement = placePainting(uiTransform(), _gameOver->_art->size());
    _gameOver->_canvas.setSize(size);
    _gameOver->_canvas.moveChild(&_gameOver->_text, panelOverPainting(uiTransform(), placement, Recti(TEXT_POSITION, _gameOver->_text.layoutBox().minSize())));
    _gameOver->_canvas.moveChild(&_gameOver->_box, panelOverPainting(uiTransform(), placement, Recti(BOX_POSITION, _gameOver->_box.layoutBox().minSize())));
}

GUIWindow_GameOver::GUIWindow_GameOver() : GUIWindow(WINDOW_GAME_OVER, {0, 0}, render->GetRenderDimensions()) {
    gameTimer->setPaused(true);
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_GAMEOVER_WINDOW;
    GameOver_Setup();
    _art = assets->getIcon("winbg.pcx");
    saveCertificate();
    engineFlags |= ENGINE_ESCAPE_ENABLED;

    this->sHint = fmt::format(
        "{}\n \n{}\n \n{}",
        localization->str(LSTR_CONGRATULATIONS_ADVENTURER),
        localization->str(LSTR_WE_HOPE_THAT_YOUVE_ENJOYED_PLAYING_MIGHT),
        localization->str(LSTR_THE_MIGHT_AND_MAGIC_VII_DEVELOPMENT_TEAM));
    _box.setText(fmt::format("{}\n \n{}", sHint, localization->str(LSTR_PRESS_ESCAPE)), BOX_WIDTH);
    _box.setVisible(false);
    _canvas.addChild(&_text, {0, 0});
    _canvas.addChild(&_box, {0, 0});
    _advanceButton.clicked().connect(this, &advanceGameOver); // Can destroy this window.
    _gui = std::make_unique<GameOverGui>(this);
}

GUIWindow_GameOver::~GUIWindow_GameOver() {
    current_screen_type = prev_screen_type;
    GameOverNoSound = false;
    gameTimer->setPaused(false);
    assets->evict(std::move(_art));
}

void GUIWindow_GameOver::Update() {
    render->DrawPainting(_art.get(), placePainting(_gui->uiTransform(), _art->size()).rect);
    _gui->paint();
}

void GUIWindow_GameOver::escape() {
    escapeGameOver(); // Can destroy this window.
}

bool GUIWindow_GameOver::advance() {
    if (!_showPopUp) {
        _showPopUp = true;
        _box.setVisible(true);
        return false;
    }
    postCommand(&returnToHarmondale, {}); // Not input, a click that comes after can't drop it.
    return true;
}

void GUIWindow_GameOver::saveCertificate() {
    UiTransform transform = render->uiTransform();
    UiTransform capture = legacyUiTransform(render->GetPresentDimensions());
    if (capture.scale > 1.0f)
        capture = UiTransform{1.0f, Pointi(0, 0), LEGACY_UI_SIZE}; // MM7_Win.Pcx is 640x480, one pixel per unit.
    render->Present();
    render->setUiTransform(capture); // After presenting, which sets the transform of the next frame.
    render->BeginScene2D();
    render->DrawQuad2D(_art, {0, 0});
    _text.layoutBox().layout(Recti(TEXT_POSITION, _text.layoutBox().minSize()));
    _text.paint();
    render->flush2D();

    // One pixel per interface unit, whatever the window size.
    RgbaImage window = render->MakeFullScreenshot();
    RgbaImage pixels = RgbaImage::uninitialized(LEGACY_UI_SIZE);
    for (int y = 0; y < pixels.height(); y++) {
        for (int x = 0; x < pixels.width(); x++) {
            Pointi pixel = render->uiTransform().toPixel({x, y});
            pixels[y][x] = window[std::clamp(pixel.y, 0, window.height() - 1)][std::clamp(pixel.x, 0, window.width() - 1)];
        }
    }
    ufs->write("MM7_Win.Pcx", pcx::encode(pixels));
    render->setUiTransform(transform);
}
