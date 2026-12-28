#include "GUIFont.h"

#include <memory>
#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Resources/ResourceManager.h"

#include "Library/Serialization/Serialization.h"

#include "Utility/Exception.h"
#include "Utility/String/Encoding.h"

// TODO(captainurist): Draw UTF-8 text once the game data is decoded at load.
static constexpr TextEncoding TEXT_ENCODING = ENCODING_ISO_8859_1; // Texts and fonts share an encoding that depends on the localization. This one gives each byte its own character.

static int parseMarkupNumber(std::u32string_view digits) {
    int result = 0;
    (void) tryDeserialize(txt::utf32ToEncoded(digits, ENCODING_UTF8), &result);
    return result;
}

static Color parseColorTag(std::u32string_view digits, const Color &defaultColor) {
    int color16 = parseMarkupNumber(digits);
    if (color16 == 0) {
        return defaultColor; // Back to default color.
    } else {
        return Color::fromC16(color16);
    }
}

GUIFont::GUIFont() = default;

GUIFont::~GUIFont() {
    ReleaseFontTex();
}

std::unique_ptr<GUIFont> GUIFont::LoadFont(std::string_view pFontFile) {
    std::unique_ptr<GUIFont> result = std::make_unique<GUIFont>();

    result->_font = Font::fromLodFont(engine->resources()->font(pFontFile), TEXT_ENCODING);
    if (!result->_font.supports(U'?'))
        throw Exception("Font '{}' has no '?' glyph to draw unsupported characters with", pFontFile);
    result->CreateFontTex();

    return result;
}

// TODO(pskelton): Save built atlas so it doesnt get recalcualted on reload?
void GUIFont::CreateFontTex() {
    ReleaseFontTex();

    int fontWidth = 0;
    for (int i = 0; i < _font.size(); i++)
        fontWidth = std::max(fontWidth, _font.metrics(i).width);
    _layout = AtlasLayout({16, 16}, {fontWidth, _font.height()});

    RgbaImage pixels = RgbaImage::solid(Color(), _layout.geometry().size());

    // Pack per-channel color weights: R is for text, G is for shadow, B & A are reserved for multi-color fonts
    // (MM3 fonts use 3 colors plus the background, and we will import them eventually).
    for (int i = 0; i < _font.size(); i++) {
        Recti cell = _layout[i];
        GrayscaleImageView image = _font.image(i);

        for (int y = 0; y < image.height(); y++)
            for (int x = 0; x < image.width(); x++)
                if (uint8_t pixel = image[y][x])
                    pixels[cell.y + y][cell.x + x] = pixel == 1 ? Color(255, 0, 0, 0) : Color(0, 255, 0, 0);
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
    return GetLineWidth(txt::encodedToUtf32(str, TEXT_ENCODING));
}

int GUIFont::GetLineWidth(std::u32string_view str) {
    int resultWidth = 0;
    GetTextLenLimitedByWidth(str, INT_MAX, resultWidth);
    return resultWidth;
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
    std::u32string chars = txt::encodedToUtf32(text, TEXT_ENCODING);
    for (int i = 0, len = chars.size(); i < len; ++i) {
        char32_t c = chars[i];
        switch (c) {
        case '\n': // New line.
            return color;
        case '\f': // Color tag.
            color = parseColorTag(chars.substr(i + 1, 5), defaultColor);
            i += 5;
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Right-justify, offset from the right border.
            break;
        default:
            int index = glyphIndex(c);
            const GlyphMetrics &metrics = _font.metrics(index);
            int charWidth = metrics.width;
            if (i > 0)
                x += metrics.leftSpacing;

            Recti cell = _layout[index];
            Recti srcRect(cell.x, cell.y, charWidth, _font.height());
            Recti dstRect(x, position.y, charWidth, _font.height());

            render->DrawTextNew(srcRect, dstRect, {color, colorTable.Black});

            x += charWidth;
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
                if (char_pxl == 2) {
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
    std::u32string chars = txt::encodedToUtf32(text, TEXT_ENCODING);
    for (int i = 0, len = chars.size(); i < len; ++i) {
        char32_t c = chars[i];
        switch (c) {
        case '\n': // New line.
            return;
        case '\f': // Color tag.
            color = parseColorTag(chars.substr(i + 1, 5), startColor);
            i += 5;
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Credits lines end with "\r\n", and the "\n" is already gone.
        case '_': // Use alternative font.
            break;
        default:
            int index = glyphIndex(c);
            const GlyphMetrics &metrics = _font.metrics(index);
            int charWidth = metrics.width;
            if (i > 0)
                uX_pos += metrics.leftSpacing;

            const uint8_t *pCharPixels = _font.image(index).pixels().data();
            DrawCharToBuff(uX_pos, pCharPixels, charWidth, _font.height(), color, shadowColor, line_width);
            uX_pos += charWidth;

            if (i < len - 1)
                uX_pos += metrics.rightSpacing;
        }
    }
}

std::string GUIFont::WrapText(std::string_view inString, int width, int uX) {
    std::u32string chars = txt::encodedToUtf32(inString, TEXT_ENCODING);
    return txt::utf32ToEncoded(FitTwoFontStringInWindow(chars, nullptr, width, uX), TEXT_ENCODING);
}

void GUIFont::DrawText(const Recti &rect, Pointi position, Color defaultColor, std::string_view text, int maxY, Color shadowColor) {
    DrawText(rect, position, defaultColor, txt::encodedToUtf32(text, TEXT_ENCODING), maxY, shadowColor);
}

void GUIFont::DrawText(const Recti &rect, Pointi position, Color defaultColor, std::u32string chars, int maxY, Color shadowColor) {
    assert(defaultColor.a > 0);

    int left_margin = 0;
    if (chars.empty())
        return;
    if (chars == U"null")
        return;

    render->BeginTextNew(_texture);

    if (!position.x)
        position.x = 12;

    if (maxY == 0)
        chars = FitTwoFontStringInWindow(chars, nullptr, rect.w, position.x);

    int out_x = position.x + rect.x;
    int out_y = position.y + rect.y;

    if (maxY != 0 && out_y + _font.height() > maxY)
        return;

    Color draw_color = defaultColor;

    for (int i = 0, len = chars.length(); i < len; i++) {
        char32_t c = chars[i];
        switch (c) {
        case '\t': // Move to next cell, offset from the left border.
            left_margin = parseMarkupNumber(chars.substr(i + 1, 3));
            i += 3;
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
            draw_color = parseColorTag(chars.substr(i + 1, 5), defaultColor);
            i += 5;
            break;
        case '\r': // Right-justify, offset from the right border.
            left_margin = parseMarkupNumber(chars.substr(i + 1, 3));
            i += 3;
            out_x = rect.x + rect.w - 1 - GetLineWidth(&chars[i]) - left_margin;
            out_y = position.y + rect.y;
            if (maxY != 0) {
                if (_font.height() + out_y - 3 > maxY)
                    return;
                break;
            }
            break;
        default:
            int index = glyphIndex(c);
            const GlyphMetrics &metrics = _font.metrics(index);
            if (i > 0)
                out_x += metrics.leftSpacing;

            Recti cell = _layout[index];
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

    std::u32string chars = txt::encodedToUtf32(text, TEXT_ENCODING);
    unsigned int pLineWidth = GetLineWidth(chars);
    if (pLineWidth < rect_width) {
        DrawText(rect, position, color, std::move(chars), 0, colorTable.Black);
        return pLineWidth;
    } else {
        int resultWidth = 0;
        chars.resize(GetTextLenLimitedByWidth(chars, rect_width, resultWidth));
        DrawText(rect, position, color, std::move(chars), 0, colorTable.Black);
        return rect_width;
    }
}

void GUIFont::DrawCreditsEntry(GUIFont *pSecondFont, int uFrameX, int uFrameY, unsigned int w, unsigned int h,
                               Color firstColor, Color secondColor, Color shadowColor, std::string_view pString,
                               RgbaImage *image) {
    std::u32string chars = txt::encodedToUtf32(pString, TEXT_ENCODING);
    std::string work_string = txt::utf32ToEncoded(FitTwoFontStringInWindow(chars, pSecondFont, w, 0), TEXT_ENCODING);

    Color *pPixels = image->pixels().data();
    Color *curr_pixel_pos = &pPixels[image->width() * uFrameY];
    int half_frameX = uFrameX >> 1;
    for (auto part : std::views::split(work_string, '\n')) {
        std::string_view line(part);
        GUIFont *currentFont = this;
        int start_str_pos = 0;
        Color currentColor = firstColor;
        if (line.starts_with('_')) {
            currentFont = pSecondFont;
            currentColor = secondColor;
            start_str_pos = 1;
        }
        int line_w = (int)(w - currentFont->GetLineWidth(line.substr(start_str_pos))) / 2;
        if (line_w < 0)
            line_w = 0;
        currentFont->DrawTextLineToBuff(currentColor, shadowColor, &curr_pixel_pos[line_w + half_frameX],
            line, image->width());
        curr_pixel_pos += image->width() * (currentFont->GetHeight() - 3);
    }
}

std::u32string GUIFont::FitTwoFontStringInWindow(std::u32string_view inString, GUIFont *pFontSecond, int width, int x) {
    assert(x < width);

    if (inString.empty())
        return {};

    GUIFont *currentFont = this;
    GUIFont *newlineFont = this;
    int lineWidth = x;
    int newlinePos = -1;
    int lastCopyPos = 0;
    std::u32string out;

    for (int i = 0; i < inString.length(); i++) {
        char32_t c = inString[i];
        switch (c) {
        case '\t': // Move to next cell, offset from the left border.
            lineWidth = parseMarkupNumber(inString.substr(i + 1, 3)) + x;
            i += 3;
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
        case '\r': // Right-justify, offset from the right border.
            return std::u32string(inString); // TODO(captainurist): this return is very sus.
        case ' ':
            lineWidth += currentFont->_font.metrics(currentFont->glyphIndex(c)).width;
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
            const GlyphMetrics &metrics = currentFont->_font.metrics(currentFont->glyphIndex(c));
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
    std::u32string wrappedText = FitTwoFontStringInWindow(txt::encodedToUtf32(text_str, TEXT_ENCODING), secondFont, width, x);
    size_t uStringLen = wrappedText.length();
    for (size_t i = 0; i < uStringLen; ++i) {
        char32_t c = wrappedText[i];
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

int GUIFont::GetTextLenLimitedByWidth(std::u32string_view str, int maxWidth, int &resultWidth) {
    int len = str.length();
    resultWidth = 0;
    for (int i = 0; i < len; ++i) {
        char32_t c = str[i];
        switch (c) {
        case '\n': // New line.
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Right-justify, offset from the right border.
            return i;
        case '\f': // Color tag.
            i += 5;
            break;
        default:
            const GlyphMetrics &metrics = _font.metrics(glyphIndex(c));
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

int GUIFont::glyphIndex(char32_t c) const {
    int result = _font.index(c);
    return result != -1 ? result : _font.index(U'?');
}
