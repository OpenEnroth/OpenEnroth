#include "GUIFont.h"

#include <cstdlib>
#include <sstream>
#include <memory>
#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Resources/ResourceManager.h"

#include "Application/GameConfig.h"

#include "Library/Logger/Logger.h"
#include "Library/TrueType/Mm7Typefaces.h"

static Color parseColorTag(const char *tag, const Color &defaultColor) {
    char color_code[20];
    strncpy(color_code, tag, 5);
    color_code[5] = 0;
    int color16 = std::strtol(color_code, nullptr, 10);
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

    result->_name = pFontFile;
    result->_font = engine->resources()->font(pFontFile);
    result->CreateFontTex();

    return result;
}

// TODO(pskelton): Save built atlas so it doesnt get recalcualted on reload?
/**
 * @param font                          Font to put into an atlas.
 * @param[out] layout                   Layout of the atlas, 16 by 16 cells as wide as the widest glyph and as
 *                                      high as the font.
 * @return                              The atlas texture.
 */
static std::unique_ptr<GraphicsImage> buildAtlas(const LodFont &font, AtlasLayout *layout) {
    int fontWidth = 0;
    for (int c = 0; c <= 255; c++)
        fontWidth = std::max(fontWidth, font.metrics(static_cast<char>(c)).width);
    *layout = AtlasLayout({16, 16}, {fontWidth, font.height()});

    RgbaImage pixels = RgbaImage::solid(Color(), layout->geometry().size());

    // Pack per-channel color weights: R is for text, G is for shadow, B & A are reserved for multi-color fonts
    // (MM3 fonts use 4 colors and we will import them eventually).
    for (size_t l = 0; l < layout->size(); l++) {
        Recti cell = (*layout)[l];
        GrayscaleImageView image = font.image(l);

        for (int y = 0; y < image.height(); y++)
            for (int x = 0; x < image.width(); x++)
                if (uint8_t pixel = image[y][x])
                    pixels[cell.y + y][cell.x + x] = pixel == 1 ? Color(0, 255, 0, 0) : Color(255, 0, 0, 0);
    }

    return GraphicsImage::Create(std::move(pixels));
}

void GUIFont::CreateFontTex() {
    ReleaseFontTex();
    _texture = buildAtlas(_font, &_layout);
}

void GUIFont::ReleaseFontTex() {
    _texture.reset();
    _scaled.reset();
    _scaledTried = false;
}

const GUIFont::ScaledFont *GUIFont::scaledFont() {
    if (_scaledTried)
        return _scaled.get();
    _scaledTried = true;

    std::string typefacePath = engine->config->graphics.TrueTypeFontPath.value();
    if (typefacePath.empty() || !findMm7Typeface(_name))
        return nullptr;

    try {
        // The table holds the English fonts, other localizations ship fonts of the same names in other code pages,
        // which differ in the upper half.
        LodFont reference = renderMm7Font(_name, 1.0f, Path(typefacePath));
        int mismatches = 0;
        for (int c = 0xC0; c <= 0xFF; c++)
            mismatches += reference.metrics(static_cast<char>(c)).width != _font.metrics(static_cast<char>(c)).width;
        if (mismatches > 32) {
            MM_INFO("Font '{}' isn't the one its typeface was matched to, it will be scaled at 1.5x", _name);
            return nullptr;
        }

        auto result = std::make_unique<ScaledFont>();
        result->font = renderMm7Font(_name, 1.5f, Path(typefacePath));
        result->texture = buildAtlas(result->font, &result->layout);
        _scaled = std::move(result);
    } catch (const std::exception &e) {
        MM_WARNING("Couldn't render font '{}' at 1.5x, the bitmap font will be scaled instead: {}", _name, e.what());
    }
    return _scaled.get();
}

void GUIFont::drawGlyph(char c, Pointi position, const TextColors &colors) {
    if (render->uiTransform().scale == 1.5f) {
        if (const ScaledFont *scaled = scaledFont()) {
            render->BeginTextNew(scaled->texture);
            Recti cell = scaled->layout[static_cast<uint8_t>(c)];
            render->DrawTextScaled(Recti(cell.topLeft(), Sizei(scaled->font.metrics(c).width, scaled->font.height())), position, colors);
            return;
        }
    }

    render->BeginTextNew(_texture);
    Recti cell = _layout[static_cast<uint8_t>(c)];
    Recti srcRect(cell.x, cell.y, _font.metrics(c).width, _font.height());
    render->DrawTextNew(srcRect, Recti(position, srcRect.size()), colors);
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
            if (i > 0)
                resultWidth += _font.metrics(c).leftSpacing;
            resultWidth += _font.metrics(c).width;
            if (i < len - 1)
                resultWidth += _font.metrics(c).rightSpacing;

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
            color = parseColorTag(&text[i + 1], defaultColor);
            i += 5;
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '\r': // Right-justify, offset from the right border.
            break;
        default:
            int charWidth = _font.metrics(c).width;
            if (charWidth == 0)
                break; // Non-supported chars have width == 0.

            if (i > 0)
                x += _font.metrics(c).leftSpacing;

            drawGlyph(c, {x, position.y}, {color, colorTable.Black});

            x += charWidth;
            if (i < len - 1)
                x += _font.metrics(c).rightSpacing;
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
            color = parseColorTag(&text[i + 1], startColor);
            i += 5;
            break;
        case '\t': // Move to next cell, offset from the left border.
        case '_': // Use alternative font.
            break;
        default:
            int charWidth = _font.metrics(c).width;
            if (charWidth == 0)
                break; // Non-supported chars have width == 0.

            if (i > 0)
                uX_pos += _font.metrics(c).leftSpacing;

            const uint8_t *pCharPixels = _font.image(c).pixels().data();
            DrawCharToBuff(uX_pos, pCharPixels, charWidth, _font.height(), color, shadowColor, line_width);
            uX_pos += charWidth;

            if (i < len - 1)
                uX_pos += _font.metrics(c).rightSpacing;
        }
    }
}

std::string GUIFont::WrapText(std::string_view inString, int width, int uX, bool return_on_carriage) {
    assert(uX < width);

    if (inString.empty())
        return {};

    int lineWidth = uX;
    int newlinePos = -1;
    int lastCopyPos = 0;
    std::string out;

    for (int i = 0; i < inString.length(); i++) {
        char c = inString[i];

        switch (c) {
        case '\t': // Move to next cell, offset from the left border.
            {
                char digits[4];
                strncpy(digits, &inString[i + 1], 3);
                digits[3] = 0;
                lineWidth = std::strtol(digits, nullptr, 10) + uX;
                i += 3;
                break;
            }
        case '\n': // New line.
            lineWidth = uX;
            newlinePos = -1;
            out += inString.substr(lastCopyPos, i - lastCopyPos);
            out += "\n";
            lastCopyPos = i + 1;
            break;
        case '\f': // Color tag.
            i += 5;
            break;
        case '\r': // Right-justify, offset from the right border.
            if (!return_on_carriage)
                return std::string(inString); // TODO(captainurist): this return is very sus.
            break;
        case ' ':
            lineWidth += _font.metrics(c).width;
            newlinePos = i;
            break;
        default:
            if (!_font.supports(c))
                break;

            if ((lineWidth + _font.metrics(c).width + _font.metrics(c).leftSpacing + _font.metrics(c).rightSpacing) < width) {
                if (i > newlinePos)
                    lineWidth += _font.metrics(c).leftSpacing;
                lineWidth += _font.metrics(c).width;
                if (i < inString.length() - 1)
                    lineWidth += _font.metrics(c).rightSpacing;
            } else {
                lineWidth = uX;
                if (newlinePos >= 0) {
                    out += inString.substr(lastCopyPos, newlinePos - lastCopyPos);
                    out += "\n";
                    i = newlinePos;
                    lastCopyPos = i + 1;
                } else {
                    out += inString.substr(lastCopyPos, i - lastCopyPos);
                    out += "\n";
                    lastCopyPos = i;
                    i--;
                }
                newlinePos = -1;
            }
        }
    }

    if (lastCopyPos < inString.length())
        out += inString.substr(lastCopyPos, inString.length() - lastCopyPos);

    return out;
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

    char Dest[6] = { 0 };
    for (int i = 0, len = text.length(); i < len; i++) {
        uint8_t c = string_base[i];
        switch (c) {
        case '\t': // Move to next cell, offset from the left border.
            strncpy(Dest, &string_base[i + 1], 3);
            Dest[3] = 0;
            i += 3;
            left_margin = std::strtol(Dest, nullptr, 10);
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
            draw_color = parseColorTag(&string_base[i + 1], defaultColor);
            i += 5;
            break;
        case '\r': // Right-justify, offset from the right border.
            strncpy(Dest, &string_base[i + 1], 3);
            Dest[3] = 0;
            i += 3;
            left_margin = std::strtol(Dest, nullptr, 10);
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

            if (i > 0)
                out_x += _font.metrics(c).leftSpacing;

            drawGlyph(c, {out_x, out_y}, {draw_color, shadowColor});

            out_x += _font.metrics(c).width;
            if (i < len - 1)
                out_x += _font.metrics(c).rightSpacing;
            break;
        }
    }
    // render->EndTextNew();
}

int GUIFont::DrawTextInRect(const Recti &rect, Pointi position, Color color, std::string_view text, int rect_width, int reverse_text) {
    assert(color.a > 0);

    char buf[4096];
    assert(text.length() < sizeof(buf));
    strncpy(buf, text.data(), text.size());
    buf[text.size()] = '\0';

    size_t pNumLen = strlen(buf);
    if (pNumLen == 0) return 0;

    unsigned int pLineWidth = GetLineWidth(buf);
    if (pLineWidth < rect_width) {
        DrawText(rect, position, color, buf, 0, colorTable.Black);
        return pLineWidth;
    } else {
        int resultWidth = 0;
        int textLen = GetTextLenLimitedByWidth(text, rect_width, resultWidth);
        if (0 <= textLen && textLen < sizeof(buf)) {
            buf[textLen] = '\0';
            DrawText(rect, position, color, buf, 0, colorTable.Black);
            return rect_width;
        } else {
            assert(false);
            return 0;
        }
    }
}

void GUIFont::DrawCreditsEntry(GUIFont *pSecondFont, int uFrameX, int uFrameY, unsigned int w, unsigned int h,
                               Color firstColor, Color secondColor, Color shadowColor, std::string_view pString,
                               RgbaImage *image) {
    std::string work_string = FitTwoFontStringInWindow(pString, pSecondFont, w, 0);
    std::istringstream stream(work_string);
    std::getline(stream, work_string);

    Color *pPixels = image->pixels().data();
    Color *curr_pixel_pos = &pPixels[image->width() * uFrameY];
    if (!work_string.empty()) {
        int half_frameX = uFrameX >> 1;
        while (!stream.eof()) {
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
            std::getline(stream, work_string);
            if (work_string.empty())
                break;
        }
    }
}

std::string GUIFont::FitTwoFontStringInWindow(std::string_view inString, GUIFont *pFontSecond, int width, int x) {
    if (inString.empty())
        return "";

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
            {
                char digits[4];
                strncpy(digits, &inString[i + 1], 3);
                digits[3] = 0;
                lineWidth = std::strtol(digits, nullptr, 10) + x;
                i += 3;
                break;
            }
        case '\n': // New line.
            lineWidth = x;
            newlinePos = -1;
            out += inString.substr(lastCopyPos, i - lastCopyPos);
            out += "\n";
            lastCopyPos = i + 1;
            currentFont = this;
            break;
        case '\f': // Color tag.
            i += 5;
            break;
        case '\r': // Surprise! Here it's just a \r\n!
            break;
        case ' ':
            lineWidth += currentFont->_font.metrics(c).width;
            newlinePos = i;
            newlineFont = currentFont;
            break;
        case '_': // Use alternative font.
            currentFont = pFontSecond;
            break;
        default:
            if (!currentFont->_font.supports(c))
                break;

            if ((lineWidth + currentFont->_font.metrics(c).width + currentFont->_font.metrics(c).leftSpacing + currentFont->_font.metrics(c).rightSpacing) < width) {
                if (i > newlinePos)
                    lineWidth += currentFont->_font.metrics(c).leftSpacing;
                lineWidth += currentFont->_font.metrics(c).width;
                if (i < inString.length() - 1)
                    lineWidth += currentFont->_font.metrics(c).rightSpacing;
            } else {
                lineWidth = x;
                currentFont = newlineFont;
                if (newlinePos >= 0) {
                    out += inString.substr(lastCopyPos, newlinePos - lastCopyPos);
                    out += "\n";
                    i = newlinePos;
                    lastCopyPos = i + 1;
                } else {
                    out += inString.substr(lastCopyPos, i - lastCopyPos);
                    out += "\n";
                    lastCopyPos = i;
                    i--;
                }
                if (currentFont == pFontSecond)
                    out += "_";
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
