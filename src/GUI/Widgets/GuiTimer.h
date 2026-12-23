#pragma once

#include "Core/Time/Duration.h"

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

/**
 * Timer of the widget toolkit, as `QTimer`. The started timers are run once a frame, see `runTimers()`, and a timer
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

    /**
     * Starts the timer, or starts it over, for a single timeout in the next frame, once this one is drawn. A timer
     * started without a delay is due in this one still if the frame's timers haven't run yet.
     */
    void startNextFrame();

    void stop();

    /**
     * @return                          Signal emitted at once for each timeout.
     */
    [[nodiscard]] SignalView<> timeout() {
        return _timeout.view();
    }

    /**
     * Emits the timeouts of the started timers that are due. The interface runs it once a frame, where it runs the
     * frame's input, see `processGuiEvents()`.
     */
    static void runTimers();

 private:
    Duration _interval;
    Duration _deadline; // Of the next timeout.
    bool _active = false;
    bool _singleShot = false;
    Signal<> _timeout{this};
};
