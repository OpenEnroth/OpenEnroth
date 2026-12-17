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
 * box. A popup over a screen is made for the frame it shows in, and `show()` lays it out and paints it over what is
 * drawn. A box can also be a part of a screen's tree.
 */
class PopupBox : public CanvasPanel {
 public:
    PopupBox();
    virtual ~PopupBox() override;

    /**
     * Adds a left-aligned label that wraps its text at `width`.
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
     * Adds a label that wraps its text at `width` and centers each line in it. Letters next to a color tag keep their
     * spacing, so a title colored by tags around it is centered like vanilla's.
     *
     * @param font                      Font of the text.
     * @param position                  Top left corner of the label in the box.
     * @param width                     Width the lines are centered in.
     * @param color                     Color of the text up to its first color tag.
     * @param text                      Text, with vanilla's color codes.
     * @return                          The label.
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
     * Moves the box into the screen with `placePopup()`, lays it out there and paints it over what is drawn.
     *
     * @param area                      Where the box goes, at its size.
     */
    void show(Recti area);

    virtual void paint() override;

 protected:
    virtual void paintBackground() override;

 private:
    std::vector<std::unique_ptr<Widget>> _owned;
    bool _clipped = false;
};

/**
 * Moves a popup into the screen like vanilla moves its popups. The box is at least 64 units tall. One that would leave
 * the screen at the left or the right goes 30 units below the mouse, one that would leave it at the top too, and one
 * that would leave it at the bottom goes 30 units above the mouse. What still doesn't fit is moved in, and a box taller
 * than the screen is cut at the bottom.
 *
 * @param area                          Where vanilla puts the popup.
 * @return                              Where it goes.
 */
[[nodiscard]] Recti placePopup(Recti area);

/**
 * Which edges of a popup border are drawn.
 */
enum class PopupBorderEdges {
    POPUP_BORDER_ALL,
    POPUP_BORDER_SIDES, // The left and the right edge, from the top to the bottom.
};
using enum PopupBorderEdges;

/**
 * Stone border of popups in the party's skin, around the inside of the widget's rectangle. Its stone is 7 units thick
 * on every side.
 */
class PopupBorder : public Widget {
 public:
    void setEdges(PopupBorderEdges edges) {
        _edges = edges;
    }

    virtual void paint() override;

 private:
    PopupBorderEdges _edges = POPUP_BORDER_ALL;
};

/**
 * Draws vanilla's popup art: parchment, and the stone border of the party's skin over it.
 *
 * @param area                          Where the popup is.
 */
void drawPopupArt(const Recti &area);

/**
 * Draws the stone border of popups in the party's skin, see `PopupBorder`.
 *
 * @param area                          Rectangle the border goes around the inside of.
 * @param edges                         Edges to draw.
 */
void drawPopupBorder(const Recti &area, PopupBorderEdges edges = POPUP_BORDER_ALL);
