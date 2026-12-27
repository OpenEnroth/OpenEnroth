#include "GUIFont.h"

#include <cstdlib>
#include <memory>
#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Resources/ResourceManager.h"

/**
 * Reads the fixed-width decimal number of a markup tag, e.g. the offset in `\tXXX`, or the color code in `\fXXXXX`.
 *
 * @param text                          Text being parsed.
 * @param[in,out] pos                   Position of the tag character, moved to the last digit.
 * @param digitCount                    Number of digits to read.
 * @return                              Parsed number.
 */
static int parseMarkupNumber(std::string_view text, int *pos, int digitCount) {
    std::string_view digits = text.substr(*pos + 1, digitCount);
    *pos += digits.size();
    return std::strtol(std::string(digits).c_str(), nullptr, 10);
}

static Color parseColorTag(std::string_view text, int *pos, const Color &defaultColor) {
    int color16 = parseMarkupNumber(text, pos, 5);
    return color16 == 0 ? defaultColor : Color::fromC16(color16); // Zero color code means back to default color.
}

GUIFont::GUIFont() = default;

GUIFont::~GUIFont() {
    ReleaseFontTex();
}

std::unique_ptr<GUIFont> GUIFont::LoadFont(std::string_view pFontFile) {
    std::unique_ptr<GUIFont> result = std::make_unique<GUIFont>();

    result->_font = engine->resources()->font(pFontFile);
    result->CreateFontTex();

    return result;
}

// TODO(pskelton): Save built atlas so it doesnt get recalcualted on reload?
void GUIFont::CreateFontTex() {
    ReleaseFontTex();

    int fontWidth = 0;
    for (int c = 0; c <= 255; c++)
        fontWidth = std::max(fontWidth, _font.metrics(static_cast<char>(c)).width);
    _layout = AtlasLayout({16, 16}, {fontWidth, _font.height()});

    RgbaImage pixels = RgbaImage::solid(Color(), _layout.geometry().size());

    // Pack per-channel color weights: R is for text, G is for shadow, B & A are reserved for multi-color fonts
    // (MM3 fonts use 4 colors and we will import them eventually).
    for (size_t l = 0; l < _layout.size(); l++) {
        Recti cell = _layout[l];
        GrayscaleImageView image = _font.image(l);

        for (int y = 0; y < image.height(); y++)
            for (int x = 0; x < image.width(); x++)
                if (uint8_t pixel = image[y][x])
                    pixels[cell.y + y][cell.x + x] = pixel == 1 ? Color(0, 255, 0, 0) : Color(255, 0, 0, 0);
    }

    _texture = GraphicsImage::Create(std::move(pixels));
}

void GUIFont::ReleaseFontTex() {
    _texture.reset();
}

int GUIFont::GetHeight() const {
    return _font.height();
}

int GUIFont::AlignText_Center(int width, std::string_view str) {
    int position = (width - GetLineWidth(str)) / 2;
    return (position < 0) ? 0 : position;
}

int GUIFont::GetLineWidth(std::string_view str) {
    int resultWidth = 0;
    GetTextLenLimitedByWidth(str, INT_MAX, resultWidth);
    return resultWidth;
}

int GUIFont::GetTextLenLimitedByWidth(std::string_view str, int maxWidth, int& resultWidth) {
    int len = str.length();
    resultWidth = 0;
    for (int i = 0; i < len; ++i) {
        char c = str[i];
        switch (c) {
        case '\n': // New line.
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Right-justify, offset from the right border.
            return i;
        case '\f': // Color tag.
            i += 5;
            break;
        default:
            if (!_font.supports(c))
                break;
            const LodFontMetrics &metrics = _font.metrics(c);
            if (i > 0)
                resultWidth += metrics.leftSpacing;
            resultWidth += metrics.width;
            if (i < len - 1)
                resultWidth += metrics.rightSpacing;

            if (resultWidth > maxWidth)
                return i;
        }
    }
    return len;
}


int GUIFont::CalcTextHeight(std::string_view str, int width, int x) {
    if (str.empty())
        return 0;

    int height = _font.height() - 6;
    std::string wrappedStr = WrapText(str, width, x);
    for (int i = 0, len = wrappedStr.length(); i < len; ++i) {
        switch (wrappedStr[i]) {
        case '\n': // New line.
            height += _font.height() - 3;
            break;
        case '\f': // Color tag.
            i += 5;
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Right-justify, offset from the right border.
            i += 3;
            break;
        default:
            break;
        }
    }

    return height;
}

std::string GUIFont::GetPageText(std::string_view str, Sizei pageSize, int x, int page) {
    if (str.empty())
        return {};

    int height = 0;
    std::string wrappedText = WrapText(str, pageSize.w, x);
    for (int i = 0, len = wrappedText.length(); i < len; ++i) {
        switch (wrappedText[i]) {
        case '\n': // New line.
            height += _font.height() - 3;
            if (height >= page * (pageSize.h - (_font.height() - 3)))
                return wrappedText.substr(i);
            break;
        case '\f': // Color tag.
            i += 5;
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Right-justify, offset from the right border.
            i += 3;
            break;
        default:
            break;
        }
        if (height >= page * pageSize.h)
            break;
    }
    return wrappedText;
}

Color GUIFont::DrawTextLine(std::string_view text, Color startColor, Color defaultColor, Pointi position) {
    assert(startColor.a > 0);

    if (text.empty())
        return startColor;

    render->BeginTextNew(_texture);

    Color color = startColor;
    int x = position.x;
    for (int i = 0, len = text.size(); i < len; ++i) {
        char c = text[i];
        switch (c) {
        case '\n': // New line.
            return color;
        case '\f': // Color tag.
            color = parseColorTag(text, &i, defaultColor);
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Right-justify, offset from the right border.
            break;
        default:
            const LodFontMetrics &metrics = _font.metrics(c);
            if (metrics.width == 0)
                break; // Non-supported chars have width == 0.

            if (i > 0)
                x += metrics.leftSpacing;

            Recti cell = _layout[static_cast<uint8_t>(c)];
            Recti srcRect(cell.x, cell.y, metrics.width, _font.height());
            Recti dstRect(x, position.y, metrics.width, _font.height());

            render->DrawTextNew(srcRect, dstRect, {color, colorTable.Black});

            x += metrics.width;
            if (i < len - 1)
                x += metrics.rightSpacing;
        }
    }
    return color;
}

void DrawCharToBuff(Color *draw_buff, const uint8_t *pCharPixels, int uCharWidth, int uCharHeight,
                    Color draw_color, Color shadowColor, int line_width) {
    assert(draw_color.a > 0);

    const uint8_t *pPixels = pCharPixels;
    for (int y = 0; y < uCharHeight; ++y) {
        for (int x = 0; x < uCharWidth; ++x) {
            uint8_t char_pxl = *pPixels++;
            if (char_pxl) {
                if (char_pxl == 1) {
                    *draw_buff = shadowColor;
                } else {
                    *draw_buff = draw_color;
                }
            }
            ++draw_buff;
        }
        draw_buff += line_width - uCharWidth;
    }
}

void GUIFont::DrawTextLineToBuff(Color startColor, Color shadowColor, Color *uX_buff_pos, std::string_view text, int line_width) {
    assert(startColor.a > 0);

    if (text.empty())
        return;

    Color color = startColor;
    Color *uX_pos = uX_buff_pos;
    for (int i = 0, len = text.size(); i < len; ++i) {
        uint8_t c = text[i];
        switch (c) {
        case '\n': // New line.
            return;
        case '\f': // Color tag.
            color = parseColorTag(text, &i, startColor);
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '_': // Use alternative font.
            break;
        default:
            const LodFontMetrics &metrics = _font.metrics(c);
            if (metrics.width == 0)
                break; // Non-supported chars have width == 0.

            if (i > 0)
                uX_pos += metrics.leftSpacing;

            const uint8_t *pCharPixels = _font.image(c).pixels().data();
            DrawCharToBuff(uX_pos, pCharPixels, metrics.width, _font.height(), color, shadowColor, line_width);
            uX_pos += metrics.width;

            if (i < len - 1)
                uX_pos += metrics.rightSpacing;
        }
    }
}

std::string GUIFont::WrapText(std::string_view inString, int width, int uX) {
    return FitTwoFontStringInWindow(inString, nullptr, width, uX);
}

void GUIFont::DrawText(const Recti &rect, Pointi position, Color defaultColor, std::string_view text, int maxY, Color shadowColor) {
    assert(defaultColor.a > 0);

    int left_margin = 0;
    if (text.empty())
        return;
    if (text == "null")
        return;

    render->BeginTextNew(_texture);

    if (!position.x)
        position.x = 12;

    std::string string_base = std::string(text);
    if (maxY == 0)
        string_base = WrapText(text, rect.w, position.x);

    int out_x = position.x + rect.x;
    int out_y = position.y + rect.y;

    if (maxY != 0 && out_y + _font.height() > maxY)
        return;

    Color draw_color = defaultColor;

    for (int i = 0, len = string_base.length(); i < len; i++) {
        uint8_t c = string_base[i];
        switch (c) {
        case '\t': // Move to next cell, offset from the left border.
            left_margin = parseMarkupNumber(string_base, &i, 3);
            out_x = position.x + rect.x + left_margin;
            break;
        case '\n': // New line.
            position.y = position.y + _font.height() - 3;
            out_y = position.y + rect.y;
            out_x = position.x + rect.x + left_margin;
            if (maxY != 0 && _font.height() + out_y - 3 > maxY)
                return;
            break;
        case '\f': // Color tag.
            draw_color = parseColorTag(string_base, &i, defaultColor);
            break;
        case '\r': // Right-justify, offset from the right border.
            left_margin = parseMarkupNumber(string_base, &i, 3);
            out_x = rect.x + rect.w - 1 - GetLineWidth(&string_base[i]) - left_margin;
            out_y = position.y + rect.y;
            if (maxY != 0) {
                if (_font.height() + out_y - 3 > maxY)
                    return;
                break;
            }
            break;
        default:
            if (!_font.supports(c))
                break;

            const LodFontMetrics &metrics = _font.metrics(c);
            if (i > 0)
                out_x += metrics.leftSpacing;

            Recti cell = _layout[c];
            Recti srcRect(cell.x, cell.y, metrics.width, _font.height());
            Recti dstRect(out_x, out_y, metrics.width, _font.height());

            render->DrawTextNew(srcRect, dstRect, {draw_color, shadowColor});

            out_x += metrics.width;
            if (i < len - 1)
                out_x += metrics.rightSpacing;
            break;
        }
    }
    // render->EndTextNew();
}

int GUIFont::DrawTextInRect(const Recti &rect, Pointi position, Color color, std::string_view text, int rect_width, int reverse_text) {
    assert(color.a > 0);

    if (text.empty())
        return 0;

    int lineWidth = GetLineWidth(text);
    if (lineWidth < rect_width) {
        DrawText(rect, position, color, text, 0, colorTable.Black);
        return lineWidth;
    }

    int resultWidth = 0;
    int textLen = GetTextLenLimitedByWidth(text, rect_width, resultWidth);
    DrawText(rect, position, color, text.substr(0, textLen), 0, colorTable.Black);
    return rect_width;
}

void GUIFont::DrawCreditsEntry(GUIFont *pSecondFont, int uFrameX, int uFrameY, unsigned int w, unsigned int h,
                               Color firstColor, Color secondColor, Color shadowColor, std::string_view pString,
                               RgbaImage *image) {
    std::string text = FitTwoFontStringInWindow(pString, pSecondFont, w, 0);

    Color *pPixels = image->pixels().data();
    Color *curr_pixel_pos = &pPixels[image->width() * uFrameY];
    int half_frameX = uFrameX >> 1;

    // TODO(captainurist): This stops at an empty line, and doesn't draw a last line without a newline.
    for (size_t start = 0, end = text.find('\n'); end != std::string::npos && end != start; start = end + 1, end = text.find('\n', start)) {
        std::string work_string = text.substr(start, end - start);
        GUIFont *currentFont = this;
        int start_str_pos = 0;
        Color currentColor = firstColor;
        if (work_string[0] == '_') {
            currentFont = pSecondFont;
            currentColor = secondColor;
            start_str_pos = 1;
        }
        int line_w = (int)(w - currentFont->GetLineWidth(&work_string[start_str_pos])) / 2;
        if (line_w < 0)
            line_w = 0;
        currentFont->DrawTextLineToBuff(currentColor, shadowColor, &curr_pixel_pos[line_w + half_frameX],
            work_string, image->width());
        curr_pixel_pos += image->width() * (currentFont->GetHeight() - 3);
    }
}

std::string GUIFont::FitTwoFontStringInWindow(std::string_view inString, GUIFont *pFontSecond, int width, int x) {
    assert(x < width);

    if (inString.empty())
        return {};

    GUIFont *currentFont = this;
    GUIFont *newlineFont = this;
    int lineWidth = x;
    int newlinePos = -1;
    int lastCopyPos = 0;
    std::string out;

    for (int i = 0; i < inString.length(); i++) {
        char c = inString[i];
        switch (c) {
        case '\t': // Move to next cell, offset from the left border.
            lineWidth = parseMarkupNumber(inString, &i, 3) + x;
            break;
        case '\n': // New line.
            lineWidth = x;
            newlinePos = -1;
            out += inString.substr(lastCopyPos, i - lastCopyPos);
            out += '\n';
            lastCopyPos = i + 1;
            currentFont = this;
            break;
        case '\f': // Color tag.
            i += 5;
            break;
        case '\r': // Right-justify, offset from the right border. With two fonts it's just a \r\n!
            if (!pFontSecond)
                return std::string(inString); // TODO(captainurist): this return is very sus.
            break;
        case ' ':
            lineWidth += currentFont->_font.metrics(c).width;
            newlinePos = i;
            newlineFont = currentFont;
            break;
        case '_': // Use alternative font.
            if (pFontSecond) {
                currentFont = pFontSecond;
                break;
            }
            [[fallthrough]];
        default:
            if (!currentFont->_font.supports(c))
                break;

            const LodFontMetrics &metrics = currentFont->_font.metrics(c);
            if ((lineWidth + metrics.width + metrics.leftSpacing + metrics.rightSpacing) < width || i == lastCopyPos) { // A line always takes its first character.
                if (i > newlinePos)
                    lineWidth += metrics.leftSpacing;
                lineWidth += metrics.width;
                if (i < inString.length() - 1)
                    lineWidth += metrics.rightSpacing;
            } else {
                lineWidth = x;
                currentFont = newlineFont;
                if (newlinePos >= 0) {
                    out += inString.substr(lastCopyPos, newlinePos - lastCopyPos);
                    out += '\n';
                    i = newlinePos;
                    lastCopyPos = i + 1;
                } else {
                    out += inString.substr(lastCopyPos, i - lastCopyPos);
                    out += '\n';
                    lastCopyPos = i;
                    i--;
                }
                if (currentFont == pFontSecond)
                    out += '_';
                newlinePos = -1;
            }
        }
    }

    if (lastCopyPos < inString.length())
        out += inString.substr(lastCopyPos, inString.length() - lastCopyPos);

    return out;
}

int GUIFont::GetStringHeightWithSecondFont(GUIFont *secondFont, std::string_view text_str, int width, int x) {
    if (text_str.empty())
        return 0;

    int uAllHeght = GetHeight() - 3;
    std::string test_string = FitTwoFontStringInWindow(text_str, secondFont, width, x);
    size_t uStringLen = test_string.length();
    for (size_t i = 0; i < uStringLen; ++i) {
        char c = test_string[i];
        switch (c) {
        case '\n': // New line.
            uAllHeght += GetHeight() - 3;
            break;
        case '\f': // Color tag.
            i += 5;
            break;
        default:
            break;
        }
    }

    return uAllHeght;
}
