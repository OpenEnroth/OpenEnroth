#include "Label.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "GUI/GUIFont.h"

#include "Utility/String/Split.h"

Label::Label() {
    setTransparentForMouseEvents(true);
}

Label::~Label() = default;

void Label::setText(std::string text) {
    if (_text == text)
        return;
    _text = std::move(text);
    updateSize();
}

void Label::setFont(GUIFont *font) {
    if (_font == font)
        return;
    _font = font;
    updateSize();
}

void Label::setColor(Color color, Color shadowColor) {
    _color = color;
    _shadowColor = shadowColor;
}

void Label::setWordWrap(bool wordWrap) {
    _wordWrap = wordWrap;
    updateSize();
}

void Label::setLineSpacing(int spacing) {
    _lineSpacing = spacing;
    updateSize();
}

void Label::setStacked(bool stacked) {
    _stacked = stacked;
    updateSize();
}

void Label::setTruncated(bool truncated) {
    _truncated = truncated;
    updateSize();
}

void Label::paint(Renderer *renderer) {
    const Marginsi &margins = layout()->margins();
    ArtScale art = this->art().translated({margins.left, margins.top});
    Sizei area = artSize();
    area.w -= margins.left + margins.right;
    area.h -= margins.top + margins.bottom;
    int wrapWidth = _wordWrap ? this->wrapWidth(layout()->contentRect().w) : 0;
    std::vector<std::string> textLines = lines(wrapWidth);
    if (textLines.empty())
        return;

    GUIFont::notifyTextDrawn(_text);

    int lineHeight = _font->GetHeight() - _lineSpacing;
    int y = (area.h - textHeight(wrapWidth)) / 2;
    Color color = _color;
    int cell = 0; // Vanilla's cell codes move the text, and a line starts in the cell where the last one moved it.
    for (std::string &line : textLines) {
        if (_truncated) {
            int lineWidth = 0;
            line.resize(_font->GetTextLenLimitedByWidth(line, area.w, lineWidth));
        }
        int width = _font->GetLineWidth(line);
        int x = 0;
        if (_alignment == LABEL_ALIGN_CENTER) {
            x += std::max(0, (area.w - width) / 2); // A line that's too long loses its end.
        } else if (_alignment == LABEL_ALIGN_RIGHT) {
            x += area.w - width;
        }
        x += cell;

        std::string_view rest = line;
        while (!rest.empty()) {
            size_t code = rest.find_first_of("\t\r");
            std::string_view piece = rest.substr(0, code);
            color = _font->drawLine(piece, art.translated({x, y}), color, _color, _shadowColor);
            if (code == std::string_view::npos || code + 4 > rest.size())
                break;
            int offset = std::strtol(std::string(rest.substr(code + 1, 3)).c_str(), nullptr, 10);
            char kind = rest[code];
            rest = rest.substr(code + 4);
            if (kind == '\t') { // Move to a cell, offset from the left edge.
                cell = offset;
                x = offset;
            } else { // Right-justify the rest of the line, offset from the right edge.
                x = area.w - _font->GetLineWidth(rest) - offset;
            }
        }
        y += lineHeight;
    }
}

int Label::textHeight(int width) const {
    std::vector<std::string> textLines = lines(width);
    if (textLines.empty())
        return 0;
    int pitch = _font->GetHeight() - _lineSpacing;
    return static_cast<int>(textLines.size()) * pitch + (_stacked ? 0 : _lineSpacing);
}

int Label::wrapWidth(int width) const {
    return std::max(ArtScale{.factor = layout()->scale()}.toArt(Pointi(width, 0)).x, 1);
}

void Label::updateSize() {
    if (_wordWrap) {
        leafLayout()->setContentSizes({0, 0});
        leafLayout()->setHeightForWidth([this](int width) {
            return ArtScale{.factor = layout()->scale()}.edge(textHeight(wrapWidth(width)));
        });
        return;
    }

    int width = 0;
    if (!_truncated)
        for (const std::string &line : lines(0))
            width = std::max(width, _font->GetLineWidth(line));
    int height = _font ? std::max(textHeight(0), _font->GetHeight() - (_stacked ? _lineSpacing : 0)) : 0;
    leafLayout()->setHeightForWidth(nullptr);
    leafLayout()->setContentSizes({width, height});
}

std::vector<std::string> Label::lines(int width) const {
    std::vector<std::string> result;
    if (!_font || _text.empty())
        return result;

    std::string text = width > 0 ? _font->WrapText(_text, width, 0) : _text;
    for (std::string_view line : split(std::string_view(text)).by('\n'))
        result.emplace_back(line);
    return result;
}
