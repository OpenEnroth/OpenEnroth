#include "Label.h"

#include <algorithm>
#include <string>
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

    int lineHeight = _font->GetHeight() - 3;
    int y = area.y + (area.h - textHeight(_wordWrap ? std::max(area.w, 1) : 0)) / 2;
    Color color = _color;
    for (const std::string &line : textLines) {
        int width = _font->GetLineWidth(line);
        int x = area.x;
        if (_alignment == LABEL_ALIGN_CENTER) {
            x += (area.w - width) / 2;
        } else if (_alignment == LABEL_ALIGN_RIGHT) {
            x += area.w - width;
        }
        color = _font->drawLine(line, {x, y}, color, _color, _shadowColor);
        y += lineHeight;
    }
}

int Label::textHeight(int width) const {
    std::vector<std::string> textLines = lines(width);
    if (textLines.empty())
        return 0;
    int height = _font->GetHeight();
    return height + (static_cast<int>(textLines.size()) - 1) * (height - 3); // Vanilla text has lines 3 units closer.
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
