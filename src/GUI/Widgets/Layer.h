#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/Geometry/Size.h"
#include "Library/Layout/GridLayout.h"
#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Widget.h"

class Gui;
class Shortcut;

/**
 * Handle for the widgets that a screen opened together. The boxes of a screen's widgets can be in different places of
 * another screen's layout, so the layout doesn't say which widgets belong together, the layer does. The `Gui` keeps
 * the layers in a stack and gives them input, a screen only sets options on its layer.
 *
 * A base layer has a root grid that fills the interface. The other layers have none, their widgets' boxes go into the
 * grids of a base layer's screen.
 */
class Layer : public SignalEndpoint {
 public:
    /**
     * Puts a base layer on top of the others.
     *
     * @param gui                       Stack to put the layer on.
     */
    explicit Layer(Gui *gui);

    /**
     * Puts a layer without a grid of its own on top of the others.
     *
     * @param base                      Base layer whose screen the layer's widgets go into. Has to outlive the layer.
     */
    explicit Layer(Layer *base);

    /**
     * Takes the layer off the stack, and its widgets off the layer.
     */
    virtual ~Layer() override;

    /**
     * @return                          This layer, or the base layer it was put over.
     */
    [[nodiscard]] const Layer *base() const {
        return _base;
    }

    /**
     * @return                          The root grid of `base()`.
     */
    [[nodiscard]] GridLayout &root() {
        return *_base->_root;
    }

    [[nodiscard]] const GridLayout &root() const {
        return *_base->_root;
    }

    /**
     * Puts a widget on the layer, over the ones that are there.
     *
     * @param widget                    Widget to add. Its box has to be put under `root()` separately.
     */
    void addWidget(Widget *widget);

    /**
     * Takes a widget off the layer. It's forgotten as hovered, grabbing or focused, and so are the widgets in it.
     *
     * @param widget                    One of `rootWidgets()`. Its box has to be taken out from under `root()`
     *                                  separately.
     */
    void removeWidget(Widget *widget);

    /**
     * @return                          Widgets that `addWidget()` put on the layer, in the order they were added.
     */
    [[nodiscard]] std::span<Widget *const> rootWidgets() const {
        return _rootWidgets;
    }

    /**
     * @return                          Every widget of the layer: each of `rootWidgets()` followed by the widgets in
     *                                  it, depth first in the order they were added.
     */
    [[nodiscard]] std::vector<Widget *> widgets() const;

    /**
     * Finds a widget by its id, as `QObject::findChild()` finds a child by its name.
     *
     * @param id                        Id of the widget, see `Widget::setId()`.
     * @return                          The first of `widgets()` that has the id and is a `T`, or null.
     */
    template<class T>
    [[nodiscard]] T *findWidget(std::string_view id) const {
        for (Widget *widget : widgets())
            if (widget->id() == id)
                if (T *result = dynamic_cast<T *>(widget))
                    return result;
        return nullptr;
    }

    /**
     * @return                          Shortcuts of the layer, followed by those of its widgets in the order of
     *                                  `widgets()`.
     */
    [[nodiscard]] std::vector<Shortcut *> shortcuts() const;

    /**
     * @return                          Widget that gets the keys while the layer is the top one. A layer under another
     *                                  keeps it.
     */
    [[nodiscard]] Widget *focusWidget() const {
        return _focus;
    }

    /**
     * @param visible                   Whether the layer is shown. A hidden one isn't drawn and takes no input. A layer
     *                                  is shown when it's made.
     */
    void setVisible(bool visible);

    [[nodiscard]] bool isVisible() const {
        return _visible;
    }

    /**
     * @param modal                     Whether the layers under this one take no shortcuts.
     */
    void setModal(bool modal) {
        _modal = modal;
    }

    [[nodiscard]] bool isModal() const {
        return _modal;
    }

    /**
     * @param part                      Whether the layer is a part of the one under it, like a conversation in a house,
     *                                  so that the one under it keeps the mouse.
     */
    void setPartOfLayerBelow(bool part) {
        _partOfLayerBelow = part;
    }

    [[nodiscard]] bool isPartOfLayerBelow() const {
        return _partOfLayerBelow;
    }

    /**
     * @param letsThrough               Function that says whether a widget of a layer under this one takes the mouse
     *                                  all the same. None does by default.
     */
    void setMouseThrough(std::function<bool(const Widget *)> letsThrough) {
        _mouseThrough = std::move(letsThrough);
    }

    /**
     * @param takesInput                Function that says whether the layer takes input now. While it's the top layer
     *                                  and doesn't, the input is dropped. A layer takes input by default.
     */
    void setTakesInput(std::function<bool()> takesInput) {
        _takesInput = std::move(takesInput);
    }

    [[nodiscard]] bool takesInput() const {
        return !_takesInput || _takesInput();
    }

    /**
     * @param wantsKey                  Function that says whether the layer wants a key press, which no shortcut gets
     *                                  then. It's asked while the layer is the top one, after its focus widget and the
     *                                  panels above that, see `Widget::shortcutOverrideEvent()`.
     */
    void setShortcutOverride(std::function<bool(const WidgetKeyEvent &)> wantsKey) {
        _shortcutOverride = std::move(wantsKey);
    }

    /**
     * @param handler                   Function that gets a key press that nothing else took while the layer is the
     *                                  top one, and says whether it took the key. Escape goes to `escapePressed()`
     *                                  when it didn't.
     */
    void setKeyHandler(std::function<bool(const WidgetKeyEvent &)> handler) {
        _keyHandler = std::move(handler);
    }

    /**
     * @param painter                   Function that paints the layer, for one that shows more than its widgets. The
     *                                  widgets are painted by `paintWidgets()`, which is all a layer paints by default.
     */
    void setPainter(std::function<void()> painter) {
        _painter = std::move(painter);
    }

    /**
     * Paints the shown ones of `rootWidgets()`, in the order they were added.
     */
    void paintWidgets();

    /**
     * @param wholeSteps                Whether a base layer's art is only scaled by whole steps, see
     *                                  `updateUiPresentation()`.
     */
    void setScalesInWholeSteps(bool wholeSteps) {
        _scalesInWholeSteps = wholeSteps;
    }

    [[nodiscard]] bool scalesInWholeSteps() const {
        return _scalesInWholeSteps;
    }

    /**
     * @return                          Signal emitted before each frame's layout while the layer is shown, to bring its
     *                                  widgets up to date with the game. A handler should only show the game. What
     *                                  changes the game or opens and closes screens belongs in another signal's
     *                                  handler, an event or a timer.
     */
    [[nodiscard]] SignalView<> updating() {
        return _updating.view();
    }

    /**
     * @return                          Signal of a base layer with the size of the interface in units, emitted before
     *                                  the layout, to adjust the grids for the size. A screen that adjusts them for
     *                                  something else too has to invalidate `root()` when that changes, see
     *                                  `Gui::needsLayout()`.
     */
    [[nodiscard]] SignalView<Sizei> aboutToLayOut() {
        return _aboutToLayOut.view();
    }

    /**
     * @return                          Signal of an Escape that nothing else took, emitted where the frame runs
     *                                  deferred calls. A held Escape doesn't emit it again.
     */
    [[nodiscard]] SignalView<> escapePressed() {
        return _escapePressed.view();
    }

 private:
    friend class Gui;
    friend class Panel;
    friend class Shortcut;
    friend class Widget;

    /**
     * Forgets a widget and the widgets in it as hovered, grabbing or focused. A grab ends with the releases of its
     * buttons.
     *
     * @param widget                    Widget that leaves the layer.
     */
    void forget(Widget *widget);

    /**
     * Leaves the layer without a focus widget, if that's the widget or in it.
     *
     * @param widget                    Widget of the layer.
     */
    void clearFocusIn(const Widget *widget);

    [[nodiscard]] bool letsMouseThrough(const Widget *widget) const {
        return _mouseThrough && _mouseThrough(widget);
    }

    [[nodiscard]] bool wantsKey(const WidgetKeyEvent &event) const {
        return _shortcutOverride && _shortcutOverride(event);
    }

    /**
     * @param event                     The press that nothing else took.
     * @return                          Whether the layer took it.
     */
    bool keyPress(const WidgetKeyEvent &event);

    void paint();

 private:
    Gui *_gui = nullptr; // Null once it's destroyed.
    Layer *_base = nullptr;
    std::optional<GridLayout> _root; // Of a base layer.
    std::vector<Widget *> _rootWidgets;
    std::vector<Shortcut *> _shortcuts; // Of the layer itself.
    Widget *_focus = nullptr;
    bool _visible = true;
    bool _modal = false;
    bool _partOfLayerBelow = false;
    bool _scalesInWholeSteps = false;
    std::function<bool(const Widget *)> _mouseThrough;
    std::function<bool()> _takesInput;
    std::function<bool(const WidgetKeyEvent &)> _shortcutOverride;
    std::function<bool(const WidgetKeyEvent &)> _keyHandler;
    std::function<void()> _painter;
    Signal<> _updating{this};
    Signal<Sizei> _aboutToLayOut{this};
    Signal<> _escapePressed{this, SIGNAL_DELIVERY_DEFERRED_INPUT};
};
