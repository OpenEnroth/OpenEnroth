#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/Geometry/Rect.h"
#include "Library/Layout/ArtScale.h"
#include "Library/Layout/LeafLayout.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Signals/SignalEndpoint.h"

class Gui;
class ContainerWidget;
class Renderer;
class Shortcut;

/**
 * Something drawn in the interface. A widget is placed by its layout, which is put into the layout of its container or
 * of its screen.
 */
class Widget : public SignalEndpoint {
 public:
    Widget();
    virtual ~Widget();

    Widget(const Widget &) = delete;
    Widget &operator=(const Widget &) = delete;

    /**
     * @param id                        Name that tests find the widget by, as `QObject::objectName()`.
     */
    void setId(std::string id) {
        _id = std::move(id);
    }

    [[nodiscard]] const std::string &id() const {
        return _id;
    }

    /**
     * @return                          Layout that places this widget, the one that goes into a layout.
     */
    [[nodiscard]] Layout *layout() {
        return _layout;
    }

    [[nodiscard]] const Layout *layout() const {
        return _layout;
    }

    /**
     * @return                          Smallest size of the widget in window pixels.
     */
    [[nodiscard]] Sizei minSize() const {
        return _layout->minSize();
    }

    /**
     * @param size                      Smallest size of the widget in place of the one its content needs, in art
     *                                  pixels, see `Layout::setMinSize()`.
     */
    void setMinSize(Sizei size) {
        _layout->setMinSize(size);
    }

    /**
     * @return                          Largest size of the widget in window pixels.
     */
    [[nodiscard]] Sizei maxSize() const {
        return _layout->maxSize();
    }

    /**
     * @param size                      Largest size of the widget in place of the one its content allows, in art
     *                                  pixels, see `Layout::setMaxSize()`.
     */
    void setMaxSize(Sizei size) {
        _layout->setMaxSize(size);
    }

    /**
     * @param size                      The one size of the widget, in art pixels.
     */
    void setFixedSize(Sizei size) {
        _layout->setFixedSize(size);
    }

    void setFixedWidth(int width) {
        _layout->setFixedWidth(width);
    }

    void setFixedHeight(int height) {
        _layout->setFixedHeight(height);
    }

    /**
     * @return                          Container this widget is in, or null.
     */
    [[nodiscard]] ContainerWidget *parent() const {
        return _parent;
    }

    /**
     * @param ancestor                  Widget to look for.
     * @return                          Whether that's this widget or a container above it.
     */
    [[nodiscard]] bool isInside(const Widget *ancestor) const;

    /**
     * @return                          The interface that the widget is in the tree of, or null.
     */
    [[nodiscard]] Gui *gui() const;

    /**
     * @return                          Widgets in this one, in the order they were added. Only a container has them.
     */
    [[nodiscard]] virtual std::span<Widget *const> children() const {
        return {};
    }

    /**
     * Finds a widget by its id, as `QObject::findChild()` finds a child by its name.
     *
     * @param id                        Id of the widget, see `setId()`.
     * @return                          The topmost shown widget that has the id and is a `T`, this one or one in it.
     *                                  Without a shown one, the topmost hidden one, or null.
     */
    template<class T>
    [[nodiscard]] T *findWidget(std::string_view id) {
        T *result = nullptr;
        for (Widget *widget : widgets()) {
            T *match = widget->id() == id ? dynamic_cast<T *>(widget) : nullptr;
            if (match && (!result || match->isVisible() || !result->isVisible()))
                result = match;
        }
        return result;
    }

    /**
     * @return                          Shortcuts that belong to this widget, in the order they were made.
     */
    [[nodiscard]] std::span<Shortcut *const> shortcuts() const {
        return _shortcuts;
    }

    /**
     * @return                          Rectangle of the widget in window pixels, as of the last layout.
     */
    [[nodiscard]] Recti rect() const;

    /**
     * @return                          Where art with its corner at the corner of `rect()` goes. A widget paints
     *                                  vanilla's art through it, and turns a mouse position into a place in the art.
     */
    [[nodiscard]] ArtScale art() const;

    /**
     * @return                          Size of `rect()` in art pixels, rounded up, but not below the minimum and not
     *                                  above the maximum of the layout. For a widget of a fixed size it's exactly that
     *                                  size.
     */
    [[nodiscard]] Sizei artSize() const;

    /**
     * @return                          Whether the widget is shown and the last layout gave it a place. False for a
     *                                  widget added or shown after that layout, and for one under an opaque page.
     */
    [[nodiscard]] bool isPlaced() const;

    /**
     * @return                          Whether the widget's layout and every layout above it are visible.
     */
    [[nodiscard]] bool isVisible() const;

    void setVisible(bool visible);

    /**
     * @return                          Whether the widget and every container above it take input.
     */
    [[nodiscard]] bool isEnabled() const;

    /**
     * @param enabled                   Whether the widget and the widgets in it take input.
     */
    void setEnabled(bool enabled);

    /**
     * @param transparent               Whether the mouse goes through the widget and the widgets in it to what's
     *                                  under them, as with Qt's `WA_TransparentForMouseEvents`, for a widget that only
     *                                  shows something. Unlike a disabled widget's, their shortcuts still act.
     */
    void setTransparentForMouseEvents(bool transparent) {
        _transparentForMouseEvents = transparent;
    }

    [[nodiscard]] bool isTransparentForMouseEvents() const {
        return _transparentForMouseEvents;
    }

    /**
     * Makes the widget the focus widget, see `Gui::focusWidget()`. While it isn't live, the focus goes back to the last
     * live widget that had it. The widget has to be in the tree of a `Gui`.
     */
    void setFocus();

    /**
     * @return                          Whether the widget gets the keys first, see `Gui::focusWidget()`.
     */
    [[nodiscard]] bool isFocused() const;

    /**
     * @return                          Whether the widget is the one that takes the mouse where it is, see
     *                                  `Gui::hoverWidget()`.
     */
    [[nodiscard]] bool isHovered() const;

    /**
     * @param hint                      Text for the status bar while the mouse is over the widget.
     */
    void setHint(std::string hint) {
        _hint = std::move(hint);
    }

    /**
     * @param hintFunction              Function that makes the status bar text while the mouse is over the widget, or
     *                                  null.
     */
    void setHintFunction(std::function<std::string()> hintFunction) {
        _hintFunction = std::move(hintFunction);
    }

    [[nodiscard]] const std::function<std::string()> &hintFunction() const {
        return _hintFunction;
    }

    /**
     * @return                          Text for the status bar while the mouse is over the widget, or empty to look at
     *                                  the container's.
     */
    [[nodiscard]] std::string hint() const;

    /**
     * Draws the widget at `rect()`.
     *
     * @param renderer                  Renderer to draw with.
     */
    virtual void paint(Renderer *renderer) {}

    /**
     * Called after every layout if the widget is shown, for a widget that keeps something outside the layout in step
     * with its rectangle. When it changes the layout, another one follows.
     */
    virtual void placed() {}

    /**
     * @param point                     Point in window pixels.
     * @return                          Topmost widget that takes the mouse there, see `hitTest()`, or null. A widget
     *                                  that isn't live, wasn't placed by the last layout or is transparent for mouse
     *                                  events is skipped with everything in it. Children count only inside `rect()`.
     */
    [[nodiscard]] Widget *widgetAt(Pointi point);

    /**
     * @param point                     Point in window pixels.
     * @return                          Whether the widget itself takes the mouse at the point, as
     *                                  `QAbstractButton::hitButton()`. That's inside `rect()` unless the widget says
     *                                  otherwise.
     */
    [[nodiscard]] virtual bool hitTest(Pointi point) const {
        return rect().contains(point);
    }

    /**
     * The call that the `Gui` makes on a widget for input, apart from `mouseDoubleClickEvent()`. It calls the handler
     * for the type of the event.
     *
     * A press, a move and a turn of the wheel go to the widget under the mouse, a key press to the focus widget. What a
     * widget doesn't take goes to the container it's in. A widget that takes a press grabs the mouse, as in Qt. Until
     * every button pressed since is up, the widget isn't live anymore or the window loses the focus, all presses, moves
     * and releases go to it alone.
     *
     * @param event                     The event, with mouse positions in window pixels.
     * @return                          Whether the widget took it.
     */
    bool event(const PlatformEvent *event);

 protected:
    /**
     * @return                          Layout of a widget that has no children, for the widget to say how large what it
     *                                  draws is.
     */
    [[nodiscard]] LeafLayout *leafLayout() {
        return &_leafLayout;
    }

    virtual bool mousePressEvent(const PlatformMouseEvent *event);

    /**
     * Called after `mousePressEvent()` for the second press of a double click, if that took the press and the widget is
     * still live, see `Gui::isLive()`.
     *
     * @param event                     The second press.
     */
    virtual void mouseDoubleClickEvent(const PlatformMouseEvent *event);

    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event);
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event);
    virtual bool wheelEvent(const PlatformWheelEvent *event);

    /**
     * @param event                     The press. A held key is pressed again and again, see `Gui::runTimers()`.
     * @return                          Whether the key is one that the widget uses. The shortcuts get the others.
     */
    virtual bool keyPressEvent(const PlatformKeyEvent *event);

    /**
     * Sets the layout that places this widget and its children, for a widget that has children. Call it from the
     * constructor, once the layout is constructed.
     *
     * @param layout                    A member of the derived class.
     */
    void setLayout(Layout *layout);

    /**
     * Takes the widget out of its container. A widget whose layout is a member calls this in its destructor, while the
     * layout is still there.
     */
    void detach();

 private:
    /**
     * @return                          This widget followed by the widgets in it, in the order they are painted.
     */
    [[nodiscard]] std::vector<Widget *> widgets();

 private:
    friend class Gui;
    friend class ContainerWidget;
    friend class Shortcut;

    std::string _id;
    LeafLayout _leafLayout;
    Layout *_layout = &_leafLayout;
    ContainerWidget *_parent = nullptr;
    Gui *_gui = nullptr; // Of the root of a tree, null for the other widgets.
    bool _enabled = true;
    bool _transparentForMouseEvents = false;
    int _layoutNumber = -1; // Of the last layout that placed the widget, see `Gui::layoutIfDirty()`.
    std::string _hint;
    std::function<std::string()> _hintFunction;
    std::vector<Shortcut *> _shortcuts;
};

/**
 * @param layout                        Layout that has been laid out.
 * @return                              The layout's geometry in the coordinates of the root of its tree.
 */
[[nodiscard]] Recti rootGeometry(const Layout *layout);
