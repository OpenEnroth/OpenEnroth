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
#include "GUI/Widgets/Gui.h"
#include "GUI/UiPresentation.h"

constexpr Recti creditsRect(389, 19, 250, 440);

GUICredits::GUICredits() :
    GUIWindow(WINDOW_CREDITS, {0, 0}, render->GetRenderDimensions(), std::make_unique<Layer>(&gui())) {
    _fontQuick = GUIFont::LoadFont("quick.fnt");
    _fontCChar = GUIFont::LoadFont("cchar.fnt");
    _mm6TitleTexture = assets->getIcon("mm6title.pcx");
    std::string text{ engine->resources()->eventsText("credits.txt").str() };
    _text = std::make_unique<CreditsText>(_fontQuick.get(), _fontCChar.get(), text, creditsRect.size());

    layer()->root().addChild(&_text->box(), 1, 1);
    layer()->root().setColumn(2, {.stretch = 1});
    layer()->root().setRow(2, {.stretch = 1});
    layer()->addWidget(_text.get());
    layer()->aboutToLayOut().connect(this, [this] {
        const UiTransform &transform = gui().uiTransform();
        Pointi position = panelOverPainting(transform, placePainting(transform, _mm6TitleTexture->size()), creditsRect);
        layer()->root().setColumn(0, {.minSize = position.x, .maxSize = position.x});
        layer()->root().setRow(0, {.minSize = position.y, .maxSize = position.y});
    });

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
    render->DrawPainting(_mm6TitleTexture, placePainting(gui().uiTransform(), _mm6TitleTexture->size()).rect);
    GUIWindow::paint();
}

void GUICredits::escape() {
    _closeRequested.emit();
}
