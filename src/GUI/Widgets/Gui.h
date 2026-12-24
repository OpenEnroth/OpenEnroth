#pragma once

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "GuiTimer.h"
#include "StackPanel.h"

class Renderer;
class Widget;

inline constexpr std::array<float, 7> GUI_SCALES = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f};

/**
 * Size of vanilla's screen, the smallest window that a screen has to fit at a scale of 1.
 */
inline constexpr Sizei LEGACY_SCREEN_SIZE = {640, 480};

/**
 * Everything the interface shows, as one tree of widgets. It lays the tree out and draws it, and gives it the input. A
 * program has one, see `gui()`.
 *
 * Three rules decide who gets input:
 * - A widget takes input only while it's live, see `isLive()`.
 * - A key goes to the focus widget first, which takes only the keys it uses. Any other key activates the live shortcut
 *   for it.
 * - The focus widget is the live one that `Widget::setFocus()` was called for last.
 */
class Gui : public SignalEndpoint {
 public:
    Gui();
    virtual ~Gui() override;

    /**
     * @return                          Root of the tree, which fills the interface. A screen that covers everything is
     *                                  a modal and opaque page of it.
     */
    [[nodiscard]] StackPanel *root() {
        return &_root;
    }

    /**
     * The one way in for input. The handlers act before it returns, and so do the calls they post, see `post()`.
     *
     * - The mouse hits what the last layout placed, see `Widget::isPlaced()`. A press goes to the widget under it, and
     *   then to the panels above that widget until one takes it, which grabs the mouse, see `Widget::event()`. The
     *   release of a button whose press was taken is taken too.
     * - A key press goes to the focus widget, then to the panels above it until one takes it, and then to the first live
     *   shortcut for the key in the order of the tree. More than one is a clash, which is logged. The release of a key
     *   whose press was taken is taken too. The presses that the player's system repeats do nothing, because the `Gui`
     *   repeats the held keys itself, see `runTimers()`.
     *
     * @param event                     The platform's event, with mouse positions in window pixels.
     * @return                          Whether a widget or a shortcut took it. An event that isn't taken is for the next
     *                                  handler.
     */
    bool event(const PlatformEvent *event);

    /**
     * Runs a call once the handler that's running returns, like one that destroys the screen of the button that was
     * just pressed. A call posted outside a handler runs before the next event or timer.
     *
     * @param call                      Function to call.
     */
    void post(std::function<void()> call);

    /**
     * Runs the timers that are due, see `GuiTimer`, and presses the held keys again, `AUTO_REPEAT_DELAY` after they went
     * down and then every `AUTO_REPEAT_INTERVAL`. Every held key repeats, also one pressed before the screen on top
     * opened. A repeated press has `PlatformKeyEvent::isAutoRepeat` set, and activates only a shortcut that repeats, see
     * `Shortcut::setRepeat()`.
     */
    void runTimers();

    /**
     * @param widget                    Widget in the tree.
     * @return                          Whether it takes input: it's shown and enabled, and no page over it blocks it, see
     *                                  `Panel::isBlocked()`.
     */
    [[nodiscard]] bool isLive(const Widget *widget) const;

    /**
     * @param widget                    Widget in the tree.
     * @return                          Whether a page over it leaves it out of the picture, see `Panel::isCovered()`.
     */
    [[nodiscard]] bool isCovered(const Widget *widget) const;

    /**
     * @param point                     Point in window pixels.
     * @return                          Widget that takes the mouse at the point, or null, see `Widget::widgetAt()`.
     */
    [[nodiscard]] Widget *widgetAt(Pointi point);

    /**
     * @return                          Widget that gets the keys first, or null.
     */
    [[nodiscard]] Widget *focusWidget() const;

    /**
     * @return                          Widget that takes the mouse where it is, as of the last move or layout, or null.
     */
    [[nodiscard]] Widget *hoverWidget() const {
        return _hovered;
    }

    /**
     * @return                          Signal for each change of `hoverWidget()`, except when the widget leaves the tree.
     */
    [[nodiscard]] SignalView<> hoverChanged() {
        return _hoverChanged.view();
    }

    /**
     * @return                          Status bar text of the widget under the mouse or of the first panel above it
     *                                  that has one, or empty.
     */
    [[nodiscard]] std::string hint() const;

    /**
     * @return                          Whether the tree was laid out since the start of the program.
     */
    [[nodiscard]] bool isLaidOut() const {
        return _layoutNumber > 0;
    }

    /**
     * @return                          Window pixels that a art pixel takes, as of the last layout.
     */
    [[nodiscard]] float scale() const {
        return _root.layoutBox()->scale();
    }

    /**
     * @return                          Signal emitted once a frame before the layout, for a screen to copy the game's
     *                                  state into its widgets. A handler shouldn't change the game.
     */
    [[nodiscard]] SignalView<> updating() {
        return _updating.view();
    }

    /**
     * Emits `updating()`.
     */
    void update() {
        _updating.emit();
    }

    /**
     * @return                          Signal with the size of the window in art pixels, rounded down, for a screen
     *                                  that adjusts its grids to the size. It's emitted before a layout, for each scale
     *                                  that `layoutIfDirty()` tries, and `scale()` is already that one.
     */
    [[nodiscard]] SignalView<Sizei> aboutToLayOut() {
        return _aboutToLayOut.view();
    }

    /**
     * Lays out the tree over the window if anything in it or the size of the window changed since the last layout, and
     * lets every shown widget know, see `Widget::placed()`. Then it updates `hoverWidget()`. It runs once a frame,
     * before `paint()`.
     *
     * The whole tree has one scale, the largest of `GUI_SCALES` that vanilla's 640x480 and the smallest size of the
     * tree fit the window at. A window too small for any of them gets the scale that fits vanilla's size.
     *
     * @param window                    Size of the window in pixels.
     */
    void layoutIfDirty(Sizei window);

    /**
     * Paints the tree, which has to be laid out, see `layoutIfDirty()`.
     *
     * @param renderer                  Renderer to draw with.
     */
    void paint(Renderer *renderer);

 private:
    friend class Panel;
    friend class Widget;

    struct HeldKey {
        GuiTimer repeatTimer;
        bool taken = false; // Whether a widget or a shortcut took the press.
    };

    /**
     * Runs the posted calls, and the calls that they post.
     */
    void runPosted();

    /**
     * @param position                  Where an event says that the mouse is.
     */
    void moveMouse(Pointi position);
    bool mousePress(const PlatformMouseEvent *event);

    /**
     * Gives a press to the widget that grabs the mouse, or to the ones under it until one takes it and grabs it.
     *
     * @param event                     The press.
     * @return                          Whether a widget took it.
     */
    bool pressWidget(const PlatformMouseEvent *event);

    bool mouseRelease(const PlatformMouseEvent *event);
    bool mouseMove(const PlatformMouseEvent *event);
    bool wheel(const PlatformWheelEvent *event);
    bool keyPress(const PlatformKeyEvent *event);
    bool keyRelease(const PlatformKeyEvent *event);

    /**
     * Sets the scale of the tree, and lets the screens adjust to it, see `aboutToLayOut()`.
     *
     * @param scale                     Window pixels that a art pixel takes.
     * @return                          Whether the tree fits the window at the scale.
     */
    bool tryScale(float scale);

    /**
     * Gives an event to a widget, and then to the panels above it until one takes it.
     *
     * @param widget                    Widget to start with, or null for nobody.
     * @param event                     The event.
     * @return                          Whether one of them took it.
     */
    static bool deliver(Widget *widget, const PlatformEvent *event);

    /**
     * Presses a key: gives it to the focus widget, the panels above that and the shortcuts, see `event()`.
     *
     * @param event                     The press.
     * @return                          Whether one of them took it.
     */
    bool deliverKey(const PlatformKeyEvent *event);

    /**
     * Activates the first live shortcut a key is bound to.
     *
     * @param event                     The press.
     * @return                          Whether the key is bound to a live shortcut, also when a repeated press didn't
     *                                  activate it.
     */
    bool tryShortcut(const PlatformKeyEvent *event);

    void setFocusWidget(Widget *widget);
    void updateHover();

    /**
     * Forgets a widget and the widgets in it as hovered, grabbing or focused. A grab ends with the releases of its
     * buttons.
     *
     * @param widget                    Widget that leaves the tree.
     */
    void forget(const Widget *widget);

    /**
     * Gives the widget that grabs the mouse the release of a button.
     *
     * @param button                    One of `_grabButtons`.
     */
    void releaseGrab(PlatformMouseButton button);

    /**
     * Lets the shown widgets know that they were placed.
     *
     * @param widget                    Widget to start with.
     */
    void place(Widget *widget);

 private:
    std::vector<std::function<void()>> _posted;
    std::vector<Widget *> _focusHistory; // The widgets that `setFocusWidget()` was called for, the last one at the end.
    std::map<PlatformKey, std::unique_ptr<HeldKey>> _heldKeys;
    Pointi _mousePosition = {-1, -1}; // Of the last mouse event, outside the window before the first one.
    PlatformMouseButtons _takenButtons; // Whose presses were taken, and that are not released yet.
    Widget *_grabber = nullptr;
    PlatformMouseButtons _grabButtons; // Pressed since `_grabber` took the first of them, and not released yet.
    Widget *_hovered = nullptr;
    int _layoutNumber = 0; // Of the last layout, counted from 1.
    Sizei _window; // Size of the window in the last layout.
    Signal<> _hoverChanged{this};
    Signal<> _updating{this};
    Signal<Sizei> _aboutToLayOut{this};
    StackPanel _root;
};
