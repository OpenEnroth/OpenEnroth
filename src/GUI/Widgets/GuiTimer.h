#pragma once

#include <functional>

#include "Core/Time/Duration.h"

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

/**
 * How long a button or an arrow shows pressed after a click, as with `QAbstractButton::animateClick()`.
 */
inline constexpr Duration PRESSED_LOOK_TIME = Duration::fromRealtimeMilliseconds(100);

/**
 * Timer of the widget toolkit, as `QTimer`. The started timers are run once a frame, see `Gui::runTimers()`, and a timer
 * that is due then emits `timeout()` once, however many of its intervals passed.
 */
class GuiTimer : public SignalEndpoint {
 public:
    GuiTimer();
    virtual ~GuiTimer() override;

    GuiTimer(const GuiTimer &) = delete;
    GuiTimer &operator=(const GuiTimer &) = delete;

    /**
     * Starts the timer, or starts it over.
     *
     * @param delay                     Time until the first timeout, on the platform's clock, see
     *                                  `Platform::tickCount()`.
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
        return _active;
    }

    /**
     * @return                          Signal emitted for each timeout.
     */
    [[nodiscard]] SignalView<> timeout() {
        return _timeout.view();
    }

    /**
     * Emits the timeouts of the started timers that are due.
     *
     * @param run                       Called with each timeout, to emit it.
     */
    static void runTimers(const std::function<void(const std::function<void()> &timeout)> &run);

 private:
    Duration _interval;
    Duration _deadline; // Of the next timeout.
    bool _active = false;
    bool _singleShot = false;
    Signal<> _timeout{this};
};
