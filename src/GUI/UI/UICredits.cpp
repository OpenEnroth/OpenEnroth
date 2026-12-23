#include "UICredits.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Resources/ResourceManager.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UIPainting.h"

constexpr Recti creditsRect(389, 19, 250, 440);

GUICredits::CreditsGui::CreditsGui(GUICredits *credits) : _credits(credits) {
    addWindow(credits);
    root().addChild(&_credits->_text->box(), 1, 1);
    root().setColumn(2, {.stretch = 1});
    root().setRow(2, {.stretch = 1});
    addWidget(_credits->_text.get(), credits);
}

void GUICredits::CreditsGui::prepareLayout(Sizei size) {
    Pointi position = panelOverPainting(uiTransform(), placePainting(uiTransform(), _credits->_mm6TitleTexture->size()), creditsRect);
    root().setColumn(0, {.minSize = position.x, .maxSize = position.x});
    root().setRow(0, {.minSize = position.y, .maxSize = position.y});
}

GUICredits::GUICredits() : GUIWindow(WINDOW_CREDITS, {0, 0}, render->GetRenderDimensions()) {
    _fontQuick = GUIFont::LoadFont("quick.fnt");
    _fontCChar = GUIFont::LoadFont("cchar.fnt");
    _mm6TitleTexture = assets->getIcon("mm6title.pcx");
    std::string text{ engine->resources()->eventsText("credits.txt").str() };
    _text = std::make_unique<CreditsText>(_fontQuick.get(), _fontCChar.get(), text, creditsRect.size());
    _gui = std::make_unique<CreditsGui>(this);
    _scrollTimer.timeout().connect(this, [this] {
        if (_text->scroll(0.25)) // TODO(captainurist): #time gotta be dt-based.
            _finished.emit();
    });
    _scrollTimer.start(Duration(), Duration());
}

GUICredits::~GUICredits() {
    assets->evict(std::move(_mm6TitleTexture));
}

void GUICredits::paint() {
    render->DrawPainting(_mm6TitleTexture, placePainting(_gui->uiTransform(), _mm6TitleTexture->size()).rect);
    GUIWindow::paint();
}

void GUICredits::escape() {
    _closeRequested.emit();
}
