#include "UICredits.h"

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Resources/ResourceManager.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIPainting.h"

#include "Utility/String/Split.h"

constexpr Recti creditsRect(389, 19, 250, 440);

GUICredits::CreditsGui::CreditsGui(GUICredits *credits) : _credits(credits) {
    root().addChild(&_credits->_text->box(), 1, 1);
    root().setColumn(2, {.stretch = 1});
    root().setRow(2, {.stretch = 1});
    addWidget(_credits->_text.get());
}

void GUICredits::CreditsGui::prepareLayout(Sizei size) {
    Pointi position = panelOverPainting(placePainting(_credits->_mm6TitleTexture->size()), creditsRect);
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
}

GUICredits::~GUICredits() {
    assets->evict(std::move(_mm6TitleTexture));
}

void GUICredits::Update() {
    render->DrawPainting(_mm6TitleTexture, placePainting(_mm6TitleTexture->size()).rect);
    _gui->paint();
    if (_text->scroll(0.25)) // TODO(captainurist): #time gotta be dt-based.
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_CreditsFinished);
}

Gui *GUICredits::gui() {
    return _gui.get();
}
