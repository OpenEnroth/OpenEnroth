#include "CreditsText.h"

#include <algorithm>
#include <string>
#include <string_view>

#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"

#include "Utility/String/Split.h"

CreditsText::CreditsText(GUIFont *font, GUIFont *headingFont, std::string_view text, Sizei size) {
    setFixedSize(size);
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

void CreditsText::paint(Renderer *renderer) {
    Recti area = rect();
    renderer->SetUIClipRect(area);
    int pixels = static_cast<int>(_scroll * renderer->uiTransform().scale); // The text moves pixel by pixel.
    for (const Line &line : _lines) {
        int y = area.y + line.y;
        if (y - _scroll + line.font->GetHeight() < area.y || y - _scroll > area.y + area.h)
            continue;
        int x = area.x + std::max(0, (area.w - line.font->GetLineWidth(line.text)) / 2);
        line.font->drawLine(line.text, {x, y}, line.color, line.color, colorTable.Black, {0, -pixels});
    }
    renderer->flush2D(); // The text has to go out while the clip rect is set.
    renderer->ResetUIClipRect();
}
