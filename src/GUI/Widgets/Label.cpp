#include "Label.h"

#include <algorithm>
#include <utility>

#include "GUI/GUIFont.h"

#include "Utility/String/Split.h"

Label::Label() = default;

Label::~Label() = default;

void Label::setText(std::string text) {
    if (_text == text)
        return;
    _text = std::move(text);
    updateSize();
}

void Label::setFont(GUIFont *font) {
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

std::vector<std::string> Label::lines(int width) const {
    std::vector<std::string> result;
    if (!_font || _text.empty())
        return result;

    std::string text = width > 0 ? _font->WrapText(_text, width, 0) : _text;
    for (std::string_view line : split(std::string_view(text)).by('\n'))
        result.emplace_back(line);
    return result;
}

int Label::textHeight(int width) const {
    std::vector<std::string> textLines = lines(width);
    if (textLines.empty())
        return 0;
    int height = _font->GetHeight();
    return height + (static_cast<int>(textLines.size()) - 1) * (height - 3); // Vanilla text has lines 3 units closer.
}

void Label::updateSize() {
    box().invalidate();
    if (_wordWrap) {
        box().setMinSize({0, 0});
        box().setHeightForWidth([](const LeafBox *box, int width) {
            return static_cast<const Label *>(static_cast<const Widget *>(box->data()))->textHeight(std::max(width, 1));
        });
        return;
    }

    box().setHeightForWidth(nullptr);
    int width = 0;
    for (const std::string &line : lines(0))
        width = std::max(width, _font->GetLineWidth(line));
    box().setMinSize({width, textHeight(0)});
}

void Label::paint() {
    Recti area = rect();
    std::vector<std::string> textLines = lines(_wordWrap ? std::max(area.w, 1) : 0);
    if (textLines.empty())
        return;

    int lineHeight = _font->GetHeight() - 3;
    int y = area.y + (area.h - textHeight(_wordWrap ? std::max(area.w, 1) : 0)) / 2;
    Color color = _color;
    for (const std::string &line : textLines) {
        int width = _font->GetLineWidth(line);
        int x = area.x;
        if (_alignment == LABEL_ALIGN_CENTER)
            x += (area.w - width) / 2;
        else if (_alignment == LABEL_ALIGN_RIGHT)
            x += area.w - width;
        color = _font->drawLine(line, {x, y}, color, _color, _shadowColor);
        y += lineHeight;
    }
}
