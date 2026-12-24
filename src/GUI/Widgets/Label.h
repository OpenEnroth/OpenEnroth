#pragma once

#include <string>
#include <vector>

#include "Library/Color/Color.h"

#include "Widget.h"

class GUIFont;

enum class LabelAlignment {
    LABEL_ALIGN_LEFT,
    LABEL_ALIGN_CENTER,
    LABEL_ALIGN_RIGHT,
};
using enum LabelAlignment;

/**
 * Text in one font. Lines break at line feeds, and with word wrap also where the label's width ends, in which case the
 * label's height follows its width. Each line is aligned on its own, and the lines are centered vertically in the
 * label's rectangle. Vanilla's cell codes work in it: `\tNNN` moves the text NNN art pixels right of the label's left
 * edge, for the lines after it too, and `\rNNN` ends the line NNN of them left of the right edge. The mouse goes
 * through a label to what's under it.
 */
class Label : public Widget {
 public:
    Label();
    virtual ~Label() override;

    void setText(std::string text);

    [[nodiscard]] const std::string &text() const {
        return _text;
    }

    void setFont(GUIFont *font);

    [[nodiscard]] GUIFont *font() const {
        return _font;
    }

    /**
     * @param color                     Color of the text, the one color tags in it switch back to.
     * @param shadowColor               Color of the shadow.
     */
    void setColor(Color color, Color shadowColor = Color(0, 0, 0));

    [[nodiscard]] Color color() const {
        return _color;
    }

    [[nodiscard]] Color shadowColor() const {
        return _shadowColor;
    }

    void setAlignment(LabelAlignment alignment) {
        _alignment = alignment;
    }

    [[nodiscard]] LabelAlignment alignment() const {
        return _alignment;
    }

    /**
     * @param wordWrap                  Whether lines break where the label's width ends. A label with word wrap takes
     *                                  any width and needs the height of its text at that width. One without needs the
     *                                  size of its text.
     */
    void setWordWrap(bool wordWrap);

    [[nodiscard]] bool isWordWrap() const {
        return _wordWrap;
    }

    /**
     * @param spacing                   Pixels that lines are closer together than the font is tall, 3 by default like
     *                                  vanilla's text.
     */
    void setLineSpacing(int spacing);

    [[nodiscard]] int lineSpacing() const {
        return _lineSpacing;
    }

    /**
     * @param stacked                   Whether the label is only as tall as its lines are apart, so that labels in the
     *                                  rows of a grid are as close together as the lines of one text. The last line can
     *                                  then reach `lineSpacing()` pixels below the label.
     */
    void setStacked(bool stacked);

    [[nodiscard]] bool isStacked() const {
        return _stacked;
    }

    /**
     * @param truncated                 Whether a line wider than the label is cut after the last character that fits,
     *                                  like vanilla's text in a rectangle. The label can be narrower than its text
     *                                  then.
     */
    void setTruncated(bool truncated);

    [[nodiscard]] bool isTruncated() const {
        return _truncated;
    }

    virtual void paint(Renderer *renderer) override;

    /**
     * @param width                     Width to break lines at in art pixels, or 0 to break only at line feeds.
     * @return                          Height of the label's text with lines broken at that width, in the same pixels.
     */
    [[nodiscard]] int textHeight(int width) const;

 private:
    void updateSize();

    /**
     * @param width                     Width of the label inside its margins, in window pixels.
     * @return                          Width to break lines at in art pixels, the most that fits.
     */
    [[nodiscard]] int wrapWidth(int width) const;

    /**
     * @param width                     Width to break lines at in art pixels, or 0 to break only at line feeds.
     * @return                          The lines of the text.
     */
    [[nodiscard]] std::vector<std::string> lines(int width) const;

 private:
    std::string _text;
    GUIFont *_font = nullptr;
    Color _color = Color(255, 255, 255);
    Color _shadowColor = Color(0, 0, 0);
    LabelAlignment _alignment = LABEL_ALIGN_LEFT;
    int _lineSpacing = 3;
    bool _wordWrap = false;
    bool _stacked = false;
    bool _truncated = false;
};
