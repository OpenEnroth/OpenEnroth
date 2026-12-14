#pragma once

#include <string>
#include <memory>

#include "Engine/Graphics/AtlasLayout.h"

#include "Library/Color/Color.h"
#include "Library/Font/Font.h"
#include "Library/Geometry/Point.h"

class GraphicsImage;

/**
 * Some notes on markup characters supported by `GUIFont` functions.
 *
 * - `\n` is a regular line feed.
 * - `\tXXX`, where `XXX` is decimal offset in pixels. Moves the caret to a position offset by `XXX` to the right from
 *   the start of the line. This is how aligned tables are implemented.
 * - `\rXXX`, where `XXX` is a decimal offset in pixels. Moves the caret so that the rest of the line is
 *   right-justified, with the given offset from the right window border. This is used e.g. in the create party screen.
 * - `\fXXXXX`, where `XXXXX` is a decimal color code for 16-bit color to use for the text that follows.
 *
 * @see Color::fromC16
 */
class GUIFont {
 public:
    GUIFont();
    ~GUIFont();

    /**
     * @param pFontFile                 Name of a font in `icons.lod`. Its glyphs are taken to be in the game data's
     *                                  encoding.
     * @return                          Loaded font.
     */
    static std::unique_ptr<GUIFont> LoadFont(std::string_view pFontFile);

    void CreateFontTex();
    void ReleaseFontTex();

    int GetHeight() const;

    /**
     * @param width                     Width of the rect to position the text in.
     * @param str                       Text to position.
     * @return                          X-offset for a call to `DrawTextLine` to make the text aligned, or 0 if the
     *                                  text overflows.
     */
    int AlignText_Center(int width, std::string_view str);

    /**
     * @param str                       Text to check.
     * @return                          Width of the first line of `str`, in pixels. Note that `\t` counts as a line
     *                                  break as it essentially starts a new table column.
     */
    int GetLineWidth(std::string_view str);

    /**
     * @param str                       Text to check.
     * @param width                     Width of the window that the text should fit into.
     * @param x                         Where does the text start relative to the window's left border?
     * @return                          Wrapped text height, in pixels.
     */
    int CalcTextHeight(std::string_view str, int width, int x);

    /**
     * @param str                       Multipage text to page-wrap.
     * @param pageSize                  Size of a single page, in pixels.
     * @param x                         Where does the text start relative to the page's left border?
     * @param page                      Page number to get the text for, starts at 0.
     * @return                          Text at the given `page`. Note that this function doesn't cut the text's tail.
     */
    std::string GetPageText(std::string_view str, Sizei pageSize, int x, int page);

    /**
     * Draws a single line of text. If provided text has more than a single line, only the 1st line is drawn.
     *
     * @param text                      Input line of text.
     * @param startColor                Color that the text should be started to be drawn with - this allows feeding
     *                                  in the color returned from the previous call to maintain correct color when
     *                                  the text is split into multiple lines.
     * @param defaultColor              The color that the text should return to on hitting a default color tag.
     * @param position                  Position to draw the text line at.
     * @return                          Color that was used to draw text at the end of the line.
     */
    Color DrawTextLine(std::string_view text, Color startColor, Color defaultColor, Pointi position);

    void DrawText(const Recti &rect, Pointi position, Color defaultColor, std::string_view text, int maxY, Color shadowColor);
    int DrawTextInRect(const Recti &rect, Pointi position,
                       Color color, std::string_view text, int rect_width,
                       int reverse_text);

    std::string WrapText(std::string_view inString, int width, int uX);

    void DrawCreditsEntry(GUIFont *pSecondFont, int uFrameX, int uFrameY,
                          unsigned int w, unsigned int h, Color firstColor,
                          Color secondColor, Color shadowColor, std::string_view pString,
                          RgbaImage *image);
    int GetStringHeightWithSecondFont(GUIFont *secondFont, std::string_view text_str, int width, int x);

 private:
    /**
     * @param inString                  Text to wrap.
     * @param pFontSecond               Font for the lines that start with `_`. If null, `_` is a regular character.
     * @param width                     Width of the window that the text should fit into.
     * @param x                         Where does the text start relative to the window's left border?
     * @return                          Wrapped text. A text with `\r` tags is returned as is.
     */
    std::u32string FitTwoFontStringInWindow(std::u32string_view inString, GUIFont *pFontSecond, int width, int x);
    void DrawTextLineToBuff(Color startColor, Color shadowColor, Color *uX_buff_pos, std::u32string_view chars, int line_width);

    /**
     * @param str                       Text to check. Should be a single line without tabs or right-justify.
     * @param maxWidth                  Width of the window that the text should fit into.
     * @param resultWidth               Width of the substring (in pixels) that fits into maxWidth.
     * @return                          Length of substring that fits into maxWidth.
     */
    int GetTextLenLimitedByWidth(std::u32string_view str, int maxWidth, int &resultWidth);
    int GetLineWidth(std::u32string_view str);
    void DrawText(const Recti &rect, Pointi position, Color defaultColor, std::u32string_view chars, int maxY, Color shadowColor);

    /**
     * @param c                         Character to look up.
     * @return                          Glyph index for the character, or for `?` if the font doesn't have it.
     */
    int glyphIndex(char32_t c) const;

 private:
    Font _font;
    AtlasLayout _layout;
    std::unique_ptr<GraphicsImage> _texture;
};

