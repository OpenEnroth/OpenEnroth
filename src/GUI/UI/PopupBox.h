#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Panel.h"
#include "GUI/Widgets/Picture.h"

#include "Library/Color/Color.h"

class GUIFont;
class GraphicsImage;

/**
 * Popup in vanilla's style: parchment in the stone border of the party's skin, with its children at points of the
 * box. A popup isn't in a screen's tree. It's made for the frame it shows in, and `show()` lays it out and paints it
 * over what is drawn.
 */
class PopupBox : public CanvasPanel {
 public:
    PopupBox();
    virtual ~PopupBox() override;

    /**
     * Adds a label set like vanilla's left-aligned popup text, which wraps at the box's right edge less the margin.
     *
     * @param font                      Font of the text.
     * @param position                  Top left corner of the text in the box.
     * @param width                     Width of the text, where it wraps.
     * @param color                     Color of the text up to its first color tag.
     * @param text                      Text, with vanilla's cell and color codes.
     * @return                          The label.
     */
    Label &addText(GUIFont *font, Pointi position, int width, Color color, std::string text);

    /**
     * Same as `addText()`, but with each line centered in the width. Letters next to a color tag keep their spacing,
     * so a title colored by tags around it is centered like vanilla's.
     */
    Label &addTitle(GUIFont *font, Pointi position, int width, Color color, std::string text);

    /**
     * @param image                     Picture to add.
     * @param position                  Its top left corner in the box.
     * @return                          The picture.
     */
    Picture &addPicture(std::shared_ptr<GraphicsImage> image, Pointi position);

    /**
     * @param widget                    Widget the box takes and paints over its parchment.
     * @param position                  Its top left corner in the box.
     * @return                          The widget.
     */
    template<class T>
    T &addWidget(std::unique_ptr<T> widget, Pointi position) {
        T &result = *widget;
        addChild(widget.get(), position);
        _owned.push_back(std::move(widget));
        return result;
    }

    /**
     * @param clipped                   Whether the children are cut 12 units inside the box's edges, like vanilla cuts
     *                                  a picture wider than the place it has in an item's popup.
     */
    void setClipped(bool clipped) {
        _clipped = clipped;
    }

    /**
     * Moves the box into the screen like vanilla moves its popups, lays it out there and paints it over what is
     * drawn. A box that would leave the screen at the right or the left goes beside the mouse vertically, one that
     * would leave it at the bottom goes above the mouse, and one still too tall is cut at the bottom.
     *
     * @param area                      Where the box goes, at its size.
     * @return                          Where it went.
     */
    Recti show(Recti area);

    virtual void paint() override;

 protected:
    virtual void paintBackground() override;

 private:
    std::vector<std::unique_ptr<Widget>> _owned;
    bool _clipped = false;
};
