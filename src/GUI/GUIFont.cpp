#include "GUIFont.h"

#include <memory>
#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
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

void GUIFont::notifyTextDrawn(std::string_view text) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_GUIWINDOW_DRAWTEXT, std::string(text));
}

// TODO(pskelton): Save built atlas so it doesnt get recalcualted on reload?
/**
 * @param font                          Font to put into an atlas.
 * @param[out] layout                   Layout of the atlas, 16 by 16 cells with at least a pixel free after the glyph,
 *                                      which are on whole pixels at any scale that's a multiple of a quarter.
 * @return                              The atlas texture, see `Renderer::BeginTextNew()`.
 */
static std::unique_ptr<GraphicsImage> buildAtlas(const Font &font, AtlasLayout *layout) {
    int fontWidth = 0;
    for (int i = 0; i < font.size(); i++)
        fontWidth = std::max(fontWidth, font.metrics(i).width);
    // The free pixels keep scaled glyphs from sampling their neighbors.
    *layout = AtlasLayout({16, 16}, {(fontWidth + 4) / 4 * 4, (font.height() + 4) / 4 * 4});

    RgbaImage pixels = RgbaImage::solid(Color(), layout->geometry().size());

    // R is for text, G is for shadow. B and the rest of A are for multi-color fonts, MM3 fonts use 3 colors plus the
    // background, and we will import them eventually.
    for (int i = 0; i < font.size(); i++) {
        Recti cell = (*layout)[i];
        GrayscaleImageView image = font.image(i);

        for (int y = 0; y < image.height(); y++)
            for (int x = 0; x < image.width(); x++)
                if (uint8_t pixel = image[y][x])
                    pixels[cell.y + y][cell.x + x] = pixel == 1 ? Color(255, 0, 0) : Color(0, 255, 0);
    }

    return GraphicsImage::Create(std::move(pixels));
}

void GUIFont::CreateFontTex() {
    ReleaseFontTex();
    _texture = buildAtlas(_font, &_layout);
}

void GUIFont::ReleaseFontTex() {
    _texture.reset();
}

void GUIFont::drawGlyph(int index, const ArtScale &art, Pointi position, const TextColors &colors) {
    render->BeginTextNew(_texture, art.factor);
    Recti cell = _layout[index];
    Recti srcRect(cell.x, cell.y, _font.metrics(index).width, _font.height());
    render->DrawTextNew(srcRect, art.point(position), colors);
}

int GUIFont::GetHeight() const {
    return _font.height();
}

int GUIFont::GetLineWidth(std::string_view str) {
    return GetLineWidth(txt::encodedToUtf32(str, TEXT_ENCODING));
}

int GUIFont::GetLineWidth(std::u32string_view str) {
    int resultWidth = 0;
    GetTextLenLimitedByWidth(str, INT_MAX, resultWidth);
    return resultWidth;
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

std::string GUIFont::truncateText(std::string_view text, int maxWidth) {
    std::u32string chars = txt::encodedToUtf32(text, TEXT_ENCODING);
    int resultWidth = 0;
    chars.resize(GetTextLenLimitedByWidth(chars, maxWidth, resultWidth));
    return txt::utf32ToEncoded(chars, TEXT_ENCODING);
}

Color GUIFont::drawLine(std::string_view text, const ArtScale &art, Color startColor, Color defaultColor, Color shadowColor) {
    assert(startColor.a > 0);

    Color color = startColor;
    int x = 0;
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
            if (i > 0)
                x += metrics.leftSpacing;

            drawGlyph(index, art, {x, 0}, {color, shadowColor});

            x += metrics.width;
            if (i < len - 1)
                x += metrics.rightSpacing;
        }
    }
    return color;
}

std::string GUIFont::WrapText(std::string_view inString, int width, int uX) {
    return FitTwoFontStringInWindow(inString, nullptr, width, uX);
}

void GUIFont::DrawText(const ArtScale &art, const Recti &rect, Pointi position, Color defaultColor, std::string_view text, int maxY, Color shadowColor) {
    notifyTextDrawn(text);
    assert(defaultColor.a > 0);

    int left_margin = 0;
    if (text.empty())
        return;
    if (text == "null")
        return;

    if (!position.x)
        position.x = 12;

    std::u32string chars = txt::encodedToUtf32(text, TEXT_ENCODING);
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
            out_x = rect.x + rect.w - 1 - GetLineWidth(chars.substr(i)) - left_margin;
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

            drawGlyph(index, art, {out_x, out_y}, {draw_color, shadowColor});

            out_x += metrics.width;
            if (i < len - 1)
                out_x += metrics.rightSpacing;
            break;
        }
    }
}

std::string GUIFont::FitTwoFontStringInWindow(std::string_view inString, GUIFont *pFontSecond, int width, int x) {
    std::u32string chars = txt::encodedToUtf32(inString, TEXT_ENCODING);
    return txt::utf32ToEncoded(FitTwoFontStringInWindow(chars, pFontSecond, width, x), TEXT_ENCODING);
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
    std::u32string wrappedStr = FitTwoFontStringInWindow(txt::encodedToUtf32(text_str, TEXT_ENCODING), secondFont, width, x);
    size_t uStringLen = wrappedStr.length();
    for (size_t i = 0; i < uStringLen; ++i) {
        char32_t c = wrappedStr[i];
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

int GUIFont::glyphIndex(char32_t c) const {
    int result = _font.index(c);
    return result != -1 ? result : _font.index(U'?');
}
