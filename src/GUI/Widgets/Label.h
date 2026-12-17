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
 * label's rectangle. Vanilla's cell codes work like in vanilla's text: `\tNNN` moves the text NNN units right of the
 * label's left edge, for the lines after it too, and `\rNNN` ends the line NNN units and the width of the code's last
 * digit left of the right edge. The mouse goes through a label to what's under it.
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

    /**
     * @param color                     Color of the text, the one color tags in it switch back to.
     * @param shadowColor               Color of the shadow.
     */
    void setColor(Color color, Color shadowColor = Color(0, 0, 0));

    void setAlignment(LabelAlignment alignment) {
        _alignment = alignment;
    }

    /**
     * @param wordWrap                  Whether lines break where the label's width ends. A label with word wrap takes
     *                                  any width and reports the height of its text at that width, or its fixed width
     *                                  and the height of its text there. One without reports the size of its text as
     *                                  its minimum.
     */
    void setWordWrap(bool wordWrap);

    /**
     * @param width                     Width the label always has, for text aligned in a fixed place, or -1 for the
     *                                  width of the text.
     */
    void setFixedWidth(int width);

    /**
     * @param height                    Height the label always has, with its text centered in it, or -1 for the height
     *                                  of the text.
     */
    void setFixedHeight(int height);

    /**
     * @param spacing                   Units that lines are closer together than the font is tall, 3 by default like
     *                                  vanilla's text.
     */
    void setLineSpacing(int spacing);

    /**
     * @param truncated                 Whether a line wider than the fixed width is cut after the last character that
     *                                  fits, like vanilla's text in a rectangle.
     */
    void setTruncated(bool truncated);

    /**
     * @param spaced                    Whether every line but the first, and the text after a cell code, starts with
     *                                  the space its first character keeps from the one before, like vanilla's text
     *                                  drawn in one go. Vanilla's titles, drawn line by line, don't have it.
     */
    void setSpacedLineStarts(bool spaced) {
        _spacedLineStarts = spaced;
    }

    virtual void paint() override;

    /**
     * @param width                     Width to break lines at, or 0 to break only at line feeds.
     * @return                          Height of the label's text with lines broken at that width.
     */
    [[nodiscard]] int textHeight(int width) const;

 private:
    void updateSize();
    [[nodiscard]] std::vector<std::string> lines(int width) const;

 private:
    std::string _text;
    GUIFont *_font = nullptr;
    Color _color = Color(255, 255, 255);
    Color _shadowColor = Color(0, 0, 0);
    LabelAlignment _alignment = LABEL_ALIGN_LEFT;
    int _lineSpacing = 3;
    bool _wordWrap = false;
    int _fixedWidth = -1;
    int _fixedHeight = -1;
    bool _truncated = false;
    bool _spacedLineStarts = false;
};
