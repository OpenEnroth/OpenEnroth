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

    void stop();

    /**
     * @return                          Signal emitted at once for each timeout.
     */
    [[nodiscard]] SignalView<> timeout() {
        return _timeout.view();
    }

    /**
     * Emits the timeouts of the started timers that are due. The interface runs it once a frame, where it updates the
     * active widget tree, see `updateUiPresentation()`.
     */
    static void runTimers();

 private:
    Duration _interval;
    Duration _deadline; // Of the next timeout.
    bool _active = false;
    Signal<> _timeout{this};
};
