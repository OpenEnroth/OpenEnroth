#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"

#include "Library/Color/Color.h"

class GUIFont;

/**
 * Where a popup opens, see `PopupFilter`. It stays there until it closes. A popup that wouldn't fit there is moved into
 * the window.
 */
enum class PopupPlacement {
    POPUP_BESIDE_MOUSE, // Right of the mouse, or left of it in the right half of the window, near the top of the view.
    POPUP_BELOW_MOUSE,  // Below the mouse, or above it where there's no room below, in the middle of the window's width.
    POPUP_AT_MOUSE,     // With its corner at the mouse.
    POPUP_OVER_VIEW,    // In the middle of the view's width, as near to the mouse as it can get in the view.
};
using enum PopupPlacement;

/**
 * Popup in vanilla's style: parchment in the stone border of the party's skin, with its children in a grid. It owns the
 * widgets in it.
 */
class Popup : public GridWidget {
 public:
    /**
     * @param placement                 Where it opens as a popup. It doesn't matter for one that a screen has in its
     *                                  own layout.
     */
    explicit Popup(PopupPlacement placement = POPUP_BELOW_MOUSE);
    virtual ~Popup() override;

    [[nodiscard]] PopupPlacement placement() const {
        return _placement;
    }

    /**
     * Makes a widget for a cell of the popup, or of a grid in it. The popup owns the widget.
     *
     * @param args                      Arguments of the widget's constructor.
     * @return                          The widget, which isn't in any container yet.
     */
    template<class T, class... Args>
    T *make(Args &&...args) {
        auto widget = std::make_unique<T>(std::forward<Args>(args)...);
        T *result = widget.get();
        _owned.push_back(std::move(widget));
        return result;
    }

    /**
     * Makes a label that breaks its lines only where the text does, and is as tall as its lines are apart.
     *
     * @param font                      Font of the text.
     * @param color                     Color of the text up to its first color tag.
     * @param text                      Text, with vanilla's cell and color codes.
     * @return                          The label.
     */
    Label *makeLabel(GUIFont *font, Color color, std::string text);

    /**
     * Makes a left-aligned label that wraps its text at the width it gets.
     *
     * @param font                      Font of the text.
     * @param color                     Color of the text up to its first color tag.
     * @param text                      Text, with vanilla's color codes.
     * @return                          The label.
     */
    Label *makeText(GUIFont *font, Color color, std::string text);

    /**
     * Makes a label that wraps its text at the width it gets and centers each line.
     *
     * @param font                      Font of the text.
     * @param color                     Color of the text up to its first color tag.
     * @param text                      Text, with vanilla's color codes.
     * @return                          The label.
     */
    Label *makeTitle(GUIFont *font, Color color, std::string text);

    virtual void paint(Renderer *renderer) override;

 protected:
    virtual void paintBackground(Renderer *renderer) override;

 private:
    PopupPlacement _placement;
    std::vector<std::unique_ptr<Widget>> _owned;
};
