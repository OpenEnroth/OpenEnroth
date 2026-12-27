#pragma once

#include <string>
#include <memory>

#include "Engine/Graphics/AtlasLayout.h"

#include "Library/Color/Color.h"
#include "Library/Color/ColorTable.h"
#include "Library/Font/Font.h"
#include "Library/Geometry/Point.h"
#include "Library/Layout/ArtScale.h"

#include "Engine/Graphics/Renderer/Renderer.h"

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

    static std::unique_ptr<GUIFont> LoadFont(std::string_view pFontFile);

    /**
     * Tells the engine's call observer that a text is drawn. `drawLine()` gets the text only in pieces.
     *
     * @param text                      The whole text.
     */
    static void notifyTextDrawn(std::string_view text);

    void CreateFontTex();
    void ReleaseFontTex();

    int GetHeight() const;

    /**
     * @param str                       Text to check.
     * @return                          Width of the first line of `str`, in pixels. Note that `\t` counts as a line
     *                                  break as it essentially starts a new table column.
     */
    int GetLineWidth(std::string_view str);

    /**
     * @param text                      Text to cut off. Should be a single line without tabs or right-justify.
     * @param maxWidth                  Width in pixels that the text should fit into.
     * @return                          Beginning of the text that fits.
     */
    std::string truncateText(std::string_view text, int maxWidth);

    /**
     * Draws one line of text. Color tags are followed, tabs and right-justify markers are skipped, and the line ends at
     * a line feed.
     *
     * @param text                      Line of text.
     * @param art                       Where the line goes, with its top left corner at the origin.
     * @param startColor                Color of the text up to the first color tag.
     * @param defaultColor              Color a default color tag switches to.
     * @param shadowColor               Color of the shadow.
     * @return                          Color of the text at the end of the line.
     */
    Color drawLine(std::string_view text, const ArtScale &art, Color startColor, Color defaultColor, Color shadowColor);

    void DrawText(const ArtScale &art, const Recti &rect, Pointi position, Color defaultColor, std::string_view text, int maxY = 0,
                  Color shadowColor = colorTable.Black);

    std::string WrapText(std::string_view inString, int width, int uX);

    int GetStringHeightWithSecondFont(GUIFont *secondFont, std::string_view text_str, int width, int x);

    /**
     * Wraps text set in two fonts, like the credits. A line that starts with `_` is in the second font.
     *
     * @param inString                  Text to wrap.
     * @param pFontSecond               Font for the lines that start with `_`. If null, `_` is a regular character.
     * @param width                     Width of the window that the text should fit into.
     * @param x                         Where does the text start relative to the window's left border?
     * @return                          Wrapped text. A text with `\r` tags is returned as is.
     */
    std::string FitTwoFontStringInWindow(std::string_view inString, GUIFont *pFontSecond, int width, int x);

 private:
    std::u32string FitTwoFontStringInWindow(std::u32string_view inString, GUIFont *pFontSecond, int width, int x);

    /**
     * @param str                       Text to check. Should be a single line without tabs or right-justify.
     * @param maxWidth                  Width of the window that the text should fit into.
     * @param resultWidth               Width of the substring (in pixels) that fits into maxWidth.
     * @return                          Length of substring that fits into maxWidth.
     */
    int GetTextLenLimitedByWidth(std::u32string_view str, int maxWidth, int &resultWidth);
    int GetLineWidth(std::u32string_view str);

    /**
     * @param c                         Character to look up.
     * @return                          Glyph index for the character, or for `?` if the font doesn't have it.
     */
    int glyphIndex(char32_t c) const;

    /**
     * Draws a glyph.
     *
     * @param index                     Glyph to draw, see `glyphIndex()`.
     * @param art                       Where the text goes.
     * @param position                  Top left corner of the glyph in the text.
     * @param colors                    Colors of the text and of its shadow.
     */
    void drawGlyph(int index, const ArtScale &art, Pointi position, const TextColors &colors);

 private:
    Font _font;
    AtlasLayout _layout;
    std::unique_ptr<GraphicsImage> _texture;
};

