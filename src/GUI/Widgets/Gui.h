#pragma once

#include <string>
#include <vector>

#include "Engine/Graphics/Renderer/UiTransform.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Interface/PlatformEnums.h"

class Layer;
class Widget;
enum class ShortcutRepeat;
struct WidgetKeyEvent;
struct WidgetWheelEvent;

/**
 * Everything the interface shows, as a stack of layers, see `Layer`. It lays the layers out and draws them, and gives
 * them the mouse and the keys. A program has one, see `gui()`.
 *
 * What's on screen is the base layer of the top layer, see `baseLayer()`, with the shown layers over it. The layers of
 * another base layer aren't updated, laid out or drawn, and take no input.
 */
class Gui {
 public:
    Gui() = default;
    ~Gui();

    Gui(const Gui &) = delete;
    Gui &operator=(const Gui &) = delete;

    /**
     * @return                          The topmost shown layer, or null.
     */
    [[nodiscard]] Layer *topLayer() const;

    /**
     * @return                          Base layer of `topLayer()`, or null. It can be a hidden one.
     */
    [[nodiscard]] const Layer *baseLayer() const;

    /**
     * @return                          Base layer that was laid out last, see `layout()`, or null when none was or that
     *                                  one was unplaced since, see `unplace()`.
     */
    [[nodiscard]] const Layer *laidOutLayer() const {
        return _laidOut;
    }

    /**
     * @param point                     Point in interface units.
     * @return                          Widget that takes the mouse at the point, or null. The layers are tried from the
     *                                  top down. The first one that has widgets and isn't a part of the one under it,
     *                                  see `Layer::setPartOfLayerBelow()`, keeps the mouse from the others, except from
     *                                  the widgets it lets through, see `Layer::setMouseThrough()`.
     */
    [[nodiscard]] Widget *widgetAt(Pointi point) const;

    /**
     * Gives a press to the widget under it, and then to the panels above that widget until one takes it. The widget
     * that takes it grabs the mouse, as in Qt: the presses of other buttons go to it too, and the grab lasts until
     * every button pressed since is up. A press of a button that the grab holds releases it first, for a release that
     * never came. The press is dropped when `takesInput()` says so.
     *
     * @param button                    The button pressed.
     * @param position                  Mouse position in interface units.
     * @param isDoubleClick             Whether the press is the second click of a double click.
     * @return                          Whether a widget took the press, or the grab did, or it was dropped.
     */
    bool mousePress(PlatformMouseButton button, Pointi position, bool isDoubleClick = false);

    /**
     * Gives the release of a button that the grab holds to the widget that grabs the mouse.
     *
     * @param button                    The button released.
     * @param position                  Mouse position in interface units.
     */
    void mouseRelease(PlatformMouseButton button, Pointi position);

    /**
     * Updates the hover, see `updateHover()`, and tells the widget that grabs the mouse that the mouse moved. A button
     * that the grab holds and the move doesn't is released first, for a release that never came. With no grab, a widget
     * under the mouse that tracks it gets the move.
     *
     * @param point                     Mouse position in interface units.
     * @param buttons                   Mouse buttons held.
     */
    void mouseMove(Pointi point, PlatformMouseButtons buttons);

    /**
     * Gives a turn of the mouse wheel to the widget under the mouse, or to the first panel above it that takes it. The
     * turn is dropped when `takesInput()` says so.
     *
     * @param event                     The turn of the wheel.
     * @return                          Whether a widget took the turn, or it was dropped.
     */
    bool wheel(const WidgetWheelEvent &event);

    /**
     * Lets the widget under the mouse know that the mouse came over it, and the one that was under it before that the
     * mouse left it, when the mouse is over another widget than in the last call. `mouseMove()` calls it, and so do
     * `updateUiPresentation()` and `layOutGui()`, as widgets can move under a mouse that rests, and Qt sends them
     * enter and leave events then.
     *
     * @param point                     Mouse position in interface units.
     */
    void updateHover(Pointi point);

    /**
     * @return                          Focus widget of `topLayer()`, or null. It gets the keys.
     */
    [[nodiscard]] Widget *focusWidget() const;

    /**
     * @return                          Whether the top layer, if there's one, takes input now, see
     *                                  `Layer::setTakesInput()`.
     */
    [[nodiscard]] bool takesInput() const;

    /**
     * Gives a key press to the layers in Qt's order. The shortcuts get it first, unless the text being typed took it or
     * the focus widget, a panel above it or the top layer wants it as a key press, see
     * `Widget::shortcutOverrideEvent()`. Then the focus widget gets it, the panels above it until one takes it, and
     * the top layer, see `Layer::setKeyHandler()`.
     *
     * For the shortcuts the layers are tried from the top one down, up to the first modal one. The first layer that has
     * an enabled shortcut for the key takes it. When it has more than one, none of them acts and the clash is logged. A
     * press that the player's system repeats activates only a shortcut that repeats with the system, see
     * `Shortcut::setRepeat()`.
     *
     * The key is dropped before all of that when `takesInput()` says so.
     *
     * @param event                     The press.
     * @return                          Whether a shortcut, a widget or the layer took the key, or it was dropped.
     */
    bool keyPress(const WidgetKeyEvent &event);

    /**
     * Activates the shortcut that `keyPress()` gives a key to again, if it's one that repeats while its key is held,
     * see `SHORTCUT_REPEAT_HELD`. The game calls it at its own rate for each key that is held, also for one pressed
     * before the shortcut's layer opened.
     *
     * @param event                     The press being repeated.
     */
    void repeatHeldKey(const WidgetKeyEvent &event);

    /**
     * @param point                     Point in interface units.
     * @return                          Status bar text of the widget under the point or of the first panel above it
     *                                  that has one, or empty.
     */
    [[nodiscard]] std::string hint(Pointi point) const;

    /**
     * @return                          Where the interface went in the window in the last layout.
     */
    [[nodiscard]] const UiTransform &uiTransform() const {
        return _uiTransform;
    }

    /**
     * Brings the widgets of the layers on screen up to date, from the bottom layer up, see `Layer::updating()`.
     */
    void updateWidgets();

    /**
     * @param transform                 Where the interface goes in the window.
     * @return                          Whether `layout()` would move anything: `baseLayer()` isn't the one laid out
     *                                  last, or the interface was somewhere else then, or a widget or a layer over it
     *                                  changed since.
     */
    [[nodiscard]] bool needsLayout(const UiTransform &transform) const;

    /**
     * Lays out the layers on screen, then lets every widget know. The ones laid out before are unplaced, see
     * `unplace()`. There has to be a top layer.
     *
     * @param transform                 Where the interface goes in the window.
     */
    void layout(const UiTransform &transform);

    /**
     * Lets the widgets that are laid out know that they stop being shown, and leaves no layer as the `laidOutLayer()`,
     * which has to be there. A grab of the mouse ends with the releases of its buttons.
     */
    void unplace();

    /**
     * Paints the layers on screen, from the bottom layer up. They have to be laid out, see `needsLayout()`.
     */
    void paint();

 private:
    friend class Layer;

    void addLayer(Layer *layer);
    void removeLayer(Layer *layer);

    /**
     * @return                          The shown layers of `baseLayer()`, from the bottom up.
     */
    [[nodiscard]] std::vector<Layer *> layersOnScreen() const;

    /**
     * @param base                      A base layer.
     * @return                          Root widgets of the layer and of those over it, hidden ones included.
     */
    [[nodiscard]] std::vector<Widget *> rootWidgetsOf(const Layer *base) const;

    [[nodiscard]] bool shortcutOverride(const WidgetKeyEvent &event);

    /**
     * Activates the shortcut a key is bound to, as Qt's `QShortcutMap::tryShortcut()`, see `keyPress()`.
     *
     * @param event                     The press.
     * @param repeat                    What repeats the press, so that only a shortcut that repeats like that is
     *                                  activated, or `SHORTCUT_REPEAT_NONE` for a key that goes down.
     * @return                          Whether the key is bound to an enabled shortcut, also when it activated none.
     */
    bool tryShortcut(const WidgetKeyEvent &event, ShortcutRepeat repeat);

    /**
     * Forgets a widget and the widgets in it as hovered or grabbing.
     *
     * @param widget                    Widget that leaves its layer.
     */
    void forget(const Widget *widget);
    void releaseGrab();

 private:
    std::vector<Layer *> _layers; // From the bottom up.
    Layer *_laidOut = nullptr;
    Widget *_grabber = nullptr;
    PlatformMouseButtons _grabButtons; // Pressed since `_grabber` took the first of them, and not released yet.
    Pointi _mousePosition; // As last told by a mouse event or `updateHover()`, for the releases that end a grab without an event.
    Widget *_hovered = nullptr;
    UiTransform _uiTransform;
};
