#include "GUI/UI/UIGameOver.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <string>
#include <utility>

#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/UIPainting.h"

#include "Application/GameOver.h"

#include "Core/Time/Time.h"

#include "Library/Image/Pcx.h"

static constexpr Recti TEXT_FRAME(84, 60, 469, 338); // Frame of the text on the certificate, centered on the art's axis at x 318.5.
static constexpr Pointi BOX_POSITION(120, 140); // On the certificate, in its pixels.
static constexpr int BOX_WIDTH = 400;

CertificateText::CertificateText() {
    _font = GUIFont::LoadFont("endgame.fnt");
    int height = _font->GetHeight();
    setSize({TEXT_FRAME.w, TEXT_FRAME.h + height});

    Duration playTime = pParty->GetPlayingTime() - gameStartingTime;
    int totalDays = std::max(1, playTime.days());
    LongCivilDuration duration = playTime.toLongCivilDuration();
    uint64_t experience = 0;
    for (const Character &character : pParty->pCharacters)
        experience += character.experience;

    assert(pParty->isPartyGood() || pParty->isPartyEvil());
    std::string ending = localization->str(pParty->isPartyGood() ? LSTR_GOOD_ENDING : LSTR_EVIL_ENDING);
    std::array<std::string, 8> texts = {
        localization->str(LSTR_CONGRATULATIONS),
        "", "", "", "",
        _font->WrapText(ending, TEXT_FRAME.w, 12),
        fmt::format("{} {} {}, {} {}, {} {} ", localization->str(LSTR_TOTAL_TIME),
                    duration.years, localization->str(duration.years != 1 ? LSTR_YEARS : LSTR_YEAR),
                    duration.months, localization->str(duration.months != 1 ? LSTR_MONTHS : LSTR_MONTH),
                    duration.days, localization->str(duration.days != 1 ? LSTR_DAYS : LSTR_DAY_CAPITALIZED)),
        localization->format(LSTR_YOUR_SCORE_LU, static_cast<uint64_t>(static_cast<int64_t>(experience) / totalDays))
    };
    std::array<int, 8> rows = {35, 0, 0, 0, 0, 5 * (height + 11), TEXT_FRAME.h - 2 * height - 5, TEXT_FRAME.h};
    for (int i = 0; i < 4; i++) {
        const Character &character = pParty->pCharacters[i];
        texts[i + 1] = localization->format(LSTR_S_THE_LEVEL_U_S, character.name, character.GetBaseLevel(),
                                            localization->className(character.classType));
        rows[i + 1] = i * (height - 2) + height + 46;
    }

    for (int i = 0; i < _lines.size(); i++) {
        Label &line = _lines[i];
        line.setFont(_font.get());
        line.setColor(colorTable.Black);
        line.setWordWrap(true);
        line.setFixedWidth(TEXT_FRAME.w - 1);
        line.setAlignment(LABEL_ALIGN_CENTER);
        line.setText(texts[i]);
        addChild(&line, {1, rows[i]});
    }
    _lines[5].setLineSpacing(0); // Vanilla sets the ending with no space taken out between lines.
}

CertificateText::~CertificateText() = default;

GUIWindow_GameOver::GameOverGui::GameOverGui(GUIWindow_GameOver *gameOver) : _gameOver(gameOver) {
    root().addChild(&_gameOver->_canvas.layoutBox(), 0, 0);
    addWidget(&_gameOver->_canvas);
}

void GUIWindow_GameOver::GameOverGui::prepareLayout(Sizei size) {
    PaintingPlacement placement = placePainting(_gameOver->_art->size());
    _gameOver->_canvas.setSize(size);
    _gameOver->_canvas.moveChild(&_gameOver->_text, panelOverPainting(placement, Recti(TEXT_FRAME.topLeft(), _gameOver->_text.layoutBox().minSize())));
    _gameOver->_canvas.moveChild(&_gameOver->_box, panelOverPainting(placement, Recti(BOX_POSITION, _gameOver->_box.layoutBox().minSize())));
}

GUIWindow_GameOver::GUIWindow_GameOver(UIMessageType releaseEvent) : GUIWindow(WINDOW_GAME_OVER, {0, 0}, render->GetRenderDimensions()), _releaseEvent(releaseEvent) {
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
    _gui = std::make_unique<GameOverGui>(this);
}

GUIWindow_GameOver::~GUIWindow_GameOver() {
    engine->_messageQueue->addMessageCurrentFrame(_releaseEvent, 0, 0);

    current_screen_type = prev_screen_type;
    GameOverNoSound = false;
    gameTimer->setPaused(false);
    assets->evict(std::move(_art));
}

void GUIWindow_GameOver::Update() {
    render->DrawPainting(_art.get(), placePainting(_art->size()).rect);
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

void GUIWindow_GameOver::saveCertificate() {
    UiTransform transform = render->uiTransform();
    render->setUiTransform(legacyUiTransform(render->GetPresentDimensions()));
    render->Present();
    render->BeginScene2D();
    render->DrawQuad2D(_art, {0, 0});
    _text.layoutBox().layout(Recti(TEXT_FRAME.topLeft(), _text.layoutBox().minSize()));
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
