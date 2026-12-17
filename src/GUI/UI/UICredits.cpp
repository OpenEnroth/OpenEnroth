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
    root().addChild(&_credits->_column.layoutBox(), 1, 1);
    root().setColumn(2, {.stretch = 1});
    root().setRow(2, {.stretch = 1});
    addWidget(&_credits->_column);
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
    _height = _fontQuick->GetStringHeightWithSecondFont(_fontCChar.get(), text, creditsRect.w, 0) + 2 * creditsRect.h;
    std::string wrapped = _fontQuick->FitTwoFontStringInWindow(text, _fontCChar.get(), creditsRect.w, 0);
    int y = creditsRect.h;
    for (std::string_view line : split(std::string_view(wrapped)).by('\n')) {
        if (line.empty())
            break; // Vanilla stops at the first empty line.
        bool heading = line.starts_with('_'); // Headings are in the second font.
        Line &entry = _lines.emplace_back();
        entry.font = heading ? _fontCChar.get() : _fontQuick.get();
        entry.color = heading ? colorTable.Primrose : colorTable.CornFlowerBlue;
        entry.text = std::string(heading ? line.substr(1) : line);
        entry.y = y;
        y += entry.font->GetHeight() - 3;
    }

    _column.setSize(creditsRect.size());
    _gui = std::make_unique<CreditsGui>(this);
}

GUICredits::~GUICredits() {
    assets->evict(std::move(_mm6TitleTexture));
}

void GUICredits::Update() {
    render->DrawPainting(_mm6TitleTexture, placePainting(_mm6TitleTexture->size()).rect);

    Recti column = _column.rect();
    render->SetUIClipRect(column);
    int top = column.y - static_cast<int>(_moveY);
    for (const Line &line : _lines) {
        int y = top + line.y;
        if (y + line.font->GetHeight() < column.y || y >= column.y + column.h)
            continue;
        int x = column.x + std::max(0, (column.w - line.font->GetLineWidth(line.text)) / 2);
        line.font->drawLine(line.text, {x, y}, line.color, line.color, colorTable.Black);
    }
    render->flush2D(); // The text has to go out while the clip rect is set.
    render->ResetUIClipRect();

    _moveY += 0.25; // TODO(captainurist): #time gotta be dt-based.
    if (_moveY >= _height)
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_CreditsFinished);
}

Gui *GUICredits::gui() {
    return _gui.get();
}
