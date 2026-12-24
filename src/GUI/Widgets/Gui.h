#pragma once

#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "Core/Time/Duration.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Clock.h"
#include "GuiTimer.h"
#include "KeyLookup.h"
#include "StackPanel.h"

class Renderer;
class Shortcut;
class Widget;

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
    /**
     * @param window                    Size of the window in pixels. A resize event changes it, see `event()`.
     * @param keys                      What the keys do, has to outlive the `Gui`.
     * @param clock                     Clock of the timers, has to outlive the `Gui`.
     */
    Gui(Sizei window, const KeyLookup *keys, const Clock *clock);
    virtual ~Gui() override;

    [[nodiscard]] const KeyLookup *keyLookup() const {
        return _keys;
    }

    /**
     * @return                          Time of the clock.
     */
    [[nodiscard]] Duration time() const {
        return _clock->time();
    }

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
     * - A new size of the window and the window losing the focus are only noted, they are never taken.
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
     * Destroys an object once the event, the timer or the update that's being handled is done, for a handler that ends
     * the screen it belongs to. An object given at another time goes with the next one of them.
     *
     * @param object                    Object to destroy.
     */
    void deleteLater(std::unique_ptr<SignalEndpoint> object);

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
     * @return                          Signal for each change of `focusWidget()`, emitted before the call that changed
     *                                  it returns, like `Widget::setVisible()`. The destructor of a widget emits
     *                                  nothing, the change comes with the next call or layout then.
     */
    [[nodiscard]] SignalView<> focusChanged() {
        return _focusChanged.view();
    }

    /**
     * @return                          Widget that takes the mouse where it is, or null.
     */
    [[nodiscard]] Widget *hoverWidget() const {
        return _hovered;
    }

    /**
     * @return                          Signal for each change of `hoverWidget()`, emitted like `focusChanged()`.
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
     * Sets how the scale of the tree is chosen while a widget is shown: it's the largest step at which the widget's
     * smallest size fits the window. In a window too small for all of them it's the scale at which that size fits. Of
     * the widgets that are shown the one given last counts, so when it's gone, the scale is chosen for the one before.
     *
     * @param steps                     Window pixels that an art pixel can take, in ascending order.
     * @param mustFit                   Widget in the tree, like the page of a screen. Its smallest size is measured at a
     *                                  scale of 1.
     */
    void setScale(std::span<const float> steps, const Widget *mustFit);

    /**
     * @return                          Window pixels that an art pixel takes, as of the last layout.
     */
    [[nodiscard]] float scaleFactor() const {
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
    void update();

    /**
     * @return                          Signal with the size of the window in art pixels, rounded down, for a screen
     *                                  that adjusts its grids to the size. It's emitted before each layout, once its scale
     *                                  is set.
     */
    [[nodiscard]] SignalView<Sizei> aboutToLayOut() {
        return _aboutToLayOut.view();
    }

    /**
     * Lays out the tree over the window if anything in it or the size of the window changed since the last layout, and
     * lets every shown widget know, see `Widget::placed()`. It chooses the scale first, see `setScale()`, and updates
     * `hoverWidget()` last. It runs once a frame, before `paint()`.
     */
    void layoutIfDirty();

    /**
     * Paints the tree, which has to be laid out, see `layoutIfDirty()`.
     *
     * @param renderer                  Renderer to draw with.
     */
    void paint(Renderer *renderer);

 private:
    friend class GuiTimer;
    friend class Panel;
    friend class StackPanel;
    friend class Widget;

    struct HeldKey {
        explicit HeldKey(Widget *root) : repeatTimer(root) {}

        GuiTimer repeatTimer;
        bool taken = false; // Whether a widget or a shortcut took the press.
    };

    struct ScaleChoice {
        std::vector<float> steps;
        const Widget *mustFit = nullptr;
    };

    /**
     * Calls handlers of the screens, and destroys what they gave to `deleteLater()` once the outermost call is done.
     *
     * @param handlers                  Function that calls them.
     */
    void handle(const std::function<void()> &handlers);

    /**
     * Runs the posted calls, and the calls that they post.
     */
    void runPosted();

    /**
     * @param event                     The platform's event.
     * @return                          Whether it was taken, see `event()`.
     */
    bool route(const PlatformEvent *event);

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
     * Scales the tree for the next layout, see `setScale()`.
     */
    void updateScale();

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

    /**
     * Announces a change of the focus and of the hovered widget, for a call that changed what's live.
     */
    void liveChanged();

    void updateFocus();
    void updateHover();

    /**
     * Forgets a widget and the widgets in it as hovered, grabbing, focused or deciding the scale, and stops their
     * timers. A grab ends with the releases of its buttons.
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
     * @param isDrawn                   Whether no page covers the widget's panel.
     */
    void place(Widget *widget, bool isDrawn);

 private:
    const KeyLookup *_keys;
    const Clock *_clock;
    std::vector<std::function<void()>> _posted;
    std::vector<std::unique_ptr<SignalEndpoint>> _deleted; // By `deleteLater()`.
    int _handleDepth = 0; // Of calls of `handle()`.
    std::vector<GuiTimer *> _timers; // The started ones.
    std::vector<Widget *> _focusHistory; // The widgets that `setFocusWidget()` was called for, the last one at the end.
    Widget *_focused = nullptr; // The one that was announced last.
    bool _isFocusForgotten = false; // Whether that one left the tree, which isn't announced yet.
    std::map<PlatformKey, std::unique_ptr<HeldKey>> _heldKeys;
    Pointi _mousePosition = {-1, -1}; // Of the last mouse event, outside the window before the first one.
    PlatformMouseButtons _takenButtons; // Whose presses were taken, and that are not released yet.
    Widget *_grabber = nullptr;
    PlatformMouseButtons _grabButtons; // Pressed since `_grabber` took the first of them, and not released yet.
    Widget *_hovered = nullptr;
    bool _isHoverForgotten = false; // As `_isFocusForgotten`.
    int _layoutNumber = 0; // Of the last layout, counted from 1.
    Sizei _window; // Size of the window in pixels.
    std::vector<ScaleChoice> _scaleChoices; // The calls of `setScale()`, the last one at the end.
    bool _isScaleChosen = false; // Whether the scale is the one for the window, `_scaledFor` and `_scaledSize`.
    const Widget *_scaledFor = nullptr;
    Sizei _scaledSize; // Smallest size of `_scaledFor` at the chosen scale.
    Signal<> _focusChanged{this};
    Signal<> _hoverChanged{this};
    Signal<> _updating{this};
    Signal<Sizei> _aboutToLayOut{this};
    StackPanel _root;
};
