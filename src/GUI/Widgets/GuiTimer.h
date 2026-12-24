#pragma once

#include "Core/Time/Duration.h"

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

class Gui;
class Widget;

/**
 * How long a button or an arrow shows pressed after a click, as with `QAbstractButton::animateClick()`.
 */
inline constexpr Duration PRESSED_LOOK_TIME = Duration::fromRealtimeMilliseconds(100);

/**
 * Timer of a widget, as `QTimer`. The started timers are run once a frame, see `Gui::runTimers()`, and a timer that is
 * due then emits `timeout()` once, however many of its intervals passed. It stops when its widget leaves the tree.
 */
class GuiTimer : public SignalEndpoint {
 public:
    /**
     * @param parent                    Widget the timer belongs to, has to outlive it.
     */
    explicit GuiTimer(Widget *parent);
    virtual ~GuiTimer() override;

    GuiTimer(const GuiTimer &) = delete;
    GuiTimer &operator=(const GuiTimer &) = delete;

    /**
     * Starts the timer, or starts it over. Its widget has to be in the tree of a `Gui`.
     *
     * @param delay                     Time until the first timeout, on the clock of the `Gui`.
     * @param interval                  Time between the timeouts after it.
     */
    void start(Duration delay, Duration interval);

    /**
     * Starts the timer, or starts it over, for a single timeout, as `QTimer::setSingleShot()` and `QTimer::start()`.
     *
     * @param delay                     Time until the timeout, see `start()`.
     */
    void startOnce(Duration delay);

    void stop();

    /**
     * @return                          Whether the timer is started and has a timeout to come.
     */
    [[nodiscard]] bool isActive() const {
        return _gui;
    }

    /**
     * @return                          Signal emitted for each timeout.
     */
    [[nodiscard]] SignalView<> timeout() {
        return _timeout.view();
    }

 private:
    friend class Gui;

    /**
     * Emits the timeout if it's due, once the time of the next one is set.
     *
     * @param now                       Time of the `Gui`'s clock.
     */
    void run(Duration now);

 private:
    Widget *_parent;
    Gui *_gui = nullptr; // That runs the timer, null while it's stopped.
    Duration _interval;
    Duration _deadline; // Of the next timeout.
    bool _singleShot = false;
    Signal<> _timeout{this};
};
