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
#include "GUI/Widgets/Gui.h"
#include "GUI/UiPresentation.h"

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

GUIWindow_GameOver::GUIWindow_GameOver() :
    GUIWindow(WINDOW_GAME_OVER, {0, 0}, render->GetRenderDimensions(), std::make_unique<Layer>(&gui())) {
    gameTimer->setPaused(true);
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_GAMEOVER_WINDOW;
    GameOver_Setup();
    _art = assets->getIcon("winbg.pcx");
    saveCertificate();
    engineFlags |= ENGINE_ESCAPE_ENABLED;

    _box.setText(fmt::format(
        "{}\n \n{}\n \n{}\n \n{}",
        localization->str(LSTR_CONGRATULATIONS_ADVENTURER),
        localization->str(LSTR_WE_HOPE_THAT_YOUVE_ENJOYED_PLAYING_MIGHT),
        localization->str(LSTR_THE_MIGHT_AND_MAGIC_VII_DEVELOPMENT_TEAM),
        localization->str(LSTR_PRESS_ESCAPE)), BOX_WIDTH);
    _box.setVisible(false);
    _canvas.addChild(&_text, {0, 0});
    _canvas.addChild(&_box, {0, 0});
    _advanceButton.clicked().connect(this, &advanceGameOver); // Can destroy this window.

    layer()->root().addChild(&_canvas.layoutBox(), 0, 0);
    layer()->root().addChild(&_advanceButton.box(), 0, 0);
    layer()->addWidget(&_canvas);
    layer()->addWidget(&_advanceButton);
    layer()->aboutToLayOut().connect(this, [this](Sizei size) {
        const UiTransform &transform = gui().uiTransform();
        PaintingPlacement placement = placePainting(transform, _art->size());
        _canvas.setSize(size);
        _canvas.moveChild(&_text, panelOverPainting(transform, placement, Recti(TEXT_POSITION, _text.layoutBox().minSize())));
        _canvas.moveChild(&_box, panelOverPainting(transform, placement, Recti(BOX_POSITION, _box.layoutBox().minSize())));
    });
}

GUIWindow_GameOver::~GUIWindow_GameOver() {
    current_screen_type = prev_screen_type;
    GameOverNoSound = false;
    gameTimer->setPaused(false);
    assets->evict(std::move(_art));
}

void GUIWindow_GameOver::paint() {
    render->DrawPainting(_art.get(), placePainting(gui().uiTransform(), _art->size()).rect);
    GUIWindow::paint();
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
