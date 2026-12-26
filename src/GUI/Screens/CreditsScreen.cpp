#include "CreditsScreen.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Resources/ResourceManager.h"

#include "GUI/GUIFont.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Widgets/PaintingPlacement.h"

#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

constexpr Recti creditsRect(389, 19, 250, 440);

CreditsScreen::CreditsScreen() {
    setScreenType(SCREEN_CREATORS);
    showAsRootPage();
    takeEscape();
    _fontQuick = GUIFont::LoadFont("quick.fnt");
    _fontCChar = GUIFont::LoadFont("cchar.fnt");
    _mm6TitleTexture = assets->getIcon("mm6title.pcx");
    std::string text{ engine->resources()->eventsText("credits.txt").str() };
    _text = std::make_unique<CreditsWidget>(_fontQuick.get(), _fontCChar.get(), text, creditsRect.size());

    _overArt.addChild(_text.get(), [this](Sizei, Sizei area) { return panelOverPainting(area, _mm6TitleTexture->size(), creditsRect); });
    page()->addChild(&_overArt, 0, 0);

    _scrollTimer.timeout().connect(this, [this] {
        if (_text->scroll(0.25)) // TODO(captainurist): #time gotta be dt-based.
            _finished.emit();
    });
    _scrollTimer.start(Duration(), Duration());
}

CreditsScreen::~CreditsScreen() {
    assets->evict(std::move(_mm6TitleTexture));
}

void CreditsScreen::paint(Renderer *renderer) {
    renderer->DrawPainting(_mm6TitleTexture, placePainting(page()->rect(), _mm6TitleTexture->size()).rect);
}

void CreditsScreen::escape() {
    _closeRequested.emit();
}
