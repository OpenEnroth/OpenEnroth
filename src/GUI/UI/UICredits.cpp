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

CreditsText::CreditsText(GUIFont *font, GUIFont *headingFont, std::string_view text, Sizei size) {
    box().setMinSize(size);
    box().setMaxSize(size);
    _height = font->GetStringHeightWithSecondFont(headingFont, text, size.w, 0) + 2 * size.h;
    std::string wrapped = font->FitTwoFontStringInWindow(text, headingFont, size.w, 0);
    int y = size.h;
    for (std::string_view line : split(std::string_view(wrapped)).by('\n')) {
        if (line.empty())
            break; // Vanilla stops at the first empty line.
        bool heading = line.starts_with('_');
        Line &entry = _lines.emplace_back();
        entry.font = heading ? headingFont : font;
        entry.color = heading ? colorTable.Primrose : colorTable.CornFlowerBlue;
        entry.text = std::string(heading ? line.substr(1) : line);
        entry.y = y;
        y += entry.font->GetHeight() - 3;
    }
}

CreditsText::~CreditsText() = default;

bool CreditsText::scroll(float units) {
    _scroll += units;
    return _scroll >= _height;
}

void CreditsText::paint() {
    Recti area = rect();
    render->SetUIClipRect(area);
    int units = static_cast<int>(_scroll);
    int pixels = static_cast<int>((_scroll - units) * render->uiTransform().scale); // The rest of the scroll, so that the text moves pixel by pixel.
    int top = area.y - units;
    for (const Line &line : _lines) {
        int y = top + line.y;
        if (y + line.font->GetHeight() < area.y || y > area.y + area.h)
            continue;
        int x = area.x + std::max(0, (area.w - line.font->GetLineWidth(line.text)) / 2);
        line.font->drawLine(line.text, {x, y}, line.color, line.color, colorTable.Black, {0, -pixels});
    }
    render->flush2D(); // The text has to go out while the clip rect is set.
    render->ResetUIClipRect();
}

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
