#include "Label.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"

#include "GUI/GUIFont.h"

#include "Utility/String/Split.h"

Label::Label() {
    setMouseTransparent(true);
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

void Label::setFixedWidth(int width) {
    _fixedWidth = width;
    updateSize();
}

void Label::setLineSpacing(int spacing) {
    _lineSpacing = spacing;
    updateSize();
}

void Label::setFixedHeight(int height) {
    _fixedHeight = height;
    updateSize();
}

void Label::setTruncated(bool truncated) {
    _truncated = truncated;
}

void Label::paint() {
    Recti area = rect();
    std::vector<std::string> textLines = lines(_wordWrap ? std::max(area.w, 1) : 0);
    if (textLines.empty())
        return;

    if (engine->callObserver)
        engine->callObserver->notify(CALL_GUIWINDOW_DRAWTEXT, _text);

    int lineHeight = _font->GetHeight() - _lineSpacing;
    int y = area.y + (area.h - textHeight(_wordWrap ? std::max(area.w, 1) : 0)) / 2;
    Color color = _color;
    int cell = 0; // Vanilla's cell codes move the text, and a line starts in the cell where the last one moved it.
    bool textStart = true;
    for (const std::string &line : textLines) {
        int width = _font->GetLineWidth(line);
        int x = area.x;
        if (_alignment == LABEL_ALIGN_CENTER) {
            x += (area.w - width) / 2;
        } else if (_alignment == LABEL_ALIGN_RIGHT) {
            x += area.w - width;
        }
        x += cell;

        std::string_view rest = line;
        while (!rest.empty()) {
            size_t code = rest.find_first_of("\t\r");
            std::string_view piece = rest.substr(0, code);
            if (_spacedLineStarts && !textStart && !piece.empty())
                x += _font->leftSpacing(piece.front());
            textStart = false;
            color = _font->drawLine(piece, {x, y}, color, _color, _shadowColor);
            if (code == std::string_view::npos || code + 4 > rest.size())
                break;
            int offset = std::strtol(std::string(rest.substr(code + 1, 3)).c_str(), nullptr, 10);
            char kind = rest[code];
            std::string_view measured = rest.substr(code + 3); // Vanilla measures the rest of the line from the code's last digit on.
            rest = rest.substr(code + 4);
            if (kind == '\t') { // Move to a cell, offset from the left edge.
                cell = offset;
                x = area.x + offset;
            } else { // Right-justify the rest of the line, offset from the right edge.
                x = area.x + area.w - 1 - _font->GetLineWidth(measured) - offset;
            }
        }
        textStart = false;
        y += lineHeight;
    }
}

int Label::textHeight(int width) const {
    std::vector<std::string> textLines = lines(width);
    if (textLines.empty())
        return 0;
    int height = _font->GetHeight();
    return height + (static_cast<int>(textLines.size()) - 1) * (height - _lineSpacing);
}

void Label::updateSize() {
    if (_wordWrap && _fixedWidth >= 0) {
        box().setHeightForWidth(nullptr);
        int height = _fixedHeight >= 0 ? _fixedHeight : textHeight(_fixedWidth);
        box().setMinSize({_fixedWidth, height});
        box().setMaxSize({_fixedWidth, height});
        return;
    }

    if (_wordWrap) {
        box().invalidate(); // The height for width changes with the text.
        box().setMinSize({0, 0});
        box().setHeightForWidth([](const LeafBox *box, int width) {
            return static_cast<const Label *>(static_cast<const Widget *>(box->data()))->textHeight(std::max(width, 1));
        });
        return;
    }

    box().setHeightForWidth(nullptr);
    int width = _fixedWidth;
    if (width < 0) {
        width = 0;
        for (const std::string &line : lines(0))
            width = std::max(width, _font->GetLineWidth(line));
    }
    int height = _fixedHeight;
    if (height < 0)
        height = _font ? std::max(textHeight(0), _font->GetHeight()) : 0;
    box().setMinSize({width, height});
    if (_fixedWidth >= 0 || _fixedHeight >= 0)
        box().setMaxSize({_fixedWidth >= 0 ? width : MAX_LAYOUT_SIZE, height});
}

std::vector<std::string> Label::lines(int width) const {
    std::vector<std::string> result;
    if (!_font || _text.empty())
        return result;

    std::string text = width > 0 ? _font->WrapText(_text, width, 0) : _text;
    for (std::string_view line : split(std::string_view(text)).by('\n')) {
        if (_truncated && _fixedWidth >= 0) {
            int lineWidth = 0;
            line = line.substr(0, _font->GetTextLenLimitedByWidth(line, _fixedWidth, lineWidth));
        }
        result.emplace_back(line);
    }
    return result;
}
