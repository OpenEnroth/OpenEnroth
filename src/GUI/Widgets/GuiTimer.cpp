#include "GuiTimer.h"

#include <algorithm>
#include <functional>
#include <vector>

#include "Engine/EngineGlobals.h"

#include "Library/Platform/Interface/Platform.h"

static std::vector<GuiTimer *> activeTimers;

static Duration platformTime() {
    return Duration::fromRealtimeMilliseconds(platform->tickCount());
}

GuiTimer::GuiTimer() = default;

GuiTimer::~GuiTimer() {
    stop();
}

void GuiTimer::start(Duration delay, Duration interval) {
    stop();
    _interval = interval;
    _deadline = platformTime() + delay;
    activeTimers.push_back(this);
    _active = true;
    _singleShot = false;
}

void GuiTimer::startOnce(Duration delay) {
    start(delay, Duration());
    _singleShot = true;
}

void GuiTimer::stop() {
    if (_active)
        std::erase(activeTimers, this);
    _active = false;
}

void GuiTimer::runTimers(const std::function<void(const std::function<void()> &timeout)> &run) {
    Duration now = platformTime();
    std::vector<GuiTimer *> timers = activeTimers; // A timeout can start, stop or destroy timers.
    for (GuiTimer *timer : timers) {
        if (!std::ranges::contains(activeTimers, timer) || now < timer->_deadline)
            continue;
        if (timer->_singleShot) {
            timer->stop();
        } else {
            timer->_deadline = std::max(timer->_deadline, now - timer->_interval) + timer->_interval; // Frames longer than the interval leave no backlog.
        }
        run([timer] { timer->_timeout.emit(); });
    }
}
