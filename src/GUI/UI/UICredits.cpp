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
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIPainting.h"

constexpr Recti creditsRect(389, 19, 250, 440);

GUICredits::CreditsGui::CreditsGui(GUICredits *credits) : _credits(credits) {
    root().addChild(&_credits->_column.layoutBox(), 1, 1);
    root().setColumn(2, {.stretch = 1});
    root().setRow(2, {.stretch = 1});
    addWidget(&_credits->_column);
}

void GUICredits::CreditsGui::prepareLayout(Sizei size) {
    Pointi position = panelOverPainting(placePainting(_credits->_mm6TitleTexture->size()), creditsRect, creditsRect.size());
    root().setColumn(0, {.minSize = position.x, .maxSize = position.x});
    root().setRow(0, {.minSize = position.y, .maxSize = position.y});
}

GUICredits::GUICredits() : GUIWindow(WINDOW_CREDITS, {0, 0}, render->GetRenderDimensions()) {
    _fontQuick = GUIFont::LoadFont("quick.fnt");
    _fontCChar = GUIFont::LoadFont("cchar.fnt");

    _mm6TitleTexture = assets->getIcon("mm6title.pcx");

    std::string text{ engine->resources()->eventsText("credits.txt").str() };
    int height = _fontQuick->GetStringHeightWithSecondFont(_fontCChar.get(), text, creditsRect.w, 0) + 2 * creditsRect.h;
    RgbaImage credits = RgbaImage::solid(Color(), creditsRect.w, height);
    _fontQuick->DrawCreditsEntry(_fontCChar.get(), 0, creditsRect.h, creditsRect.w, height, colorTable.CornFlowerBlue, colorTable.Primrose, colorTable.Black, text, &credits);
    _creditsTexture = GraphicsImage::Create(std::move(credits));

    _column.setSize(creditsRect.size());
    _gui = std::make_unique<CreditsGui>(this);
}

GUICredits::~GUICredits() {
    assets->evict(std::move(_mm6TitleTexture));
}

Gui *GUICredits::gui() {
    return _gui.get();
}

void GUICredits::Update() {
    const UiTransform &transform = render->uiTransform();
    PaintingPlacement placement = placePainting(_mm6TitleTexture->size());
    if (placement.factor == 1.0f && transform.scale == 1.0f) {
        render->DrawQuad2D(_mm6TitleTexture, Pointi((transform.size.w - _mm6TitleTexture->width()) / 2, (transform.size.h - _mm6TitleTexture->height()) / 2));
    } else {
        render->DrawPainting(_mm6TitleTexture, placement.rect);
    }

    Recti column = _column.rect();
    render->SetUIClipRect(column);
    render->DrawQuad2D(_creditsTexture, {column.x, static_cast<int>(column.y - _moveY)});
    render->ResetUIClipRect();

    _moveY += 0.25; // TODO(captainurist): #time gotta be dt-based.
    if (_moveY >= _creditsTexture->height())
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_CreditsFinished);
}
