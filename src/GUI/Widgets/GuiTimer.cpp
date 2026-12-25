#include "GuiTimer.h"

#include <algorithm>
#include <cassert>
#include <vector>

#include "Gui.h"
#include "Widget.h"

GuiTimer::GuiTimer(Widget *parent) : _parent(parent) {
    assert(parent);
}

GuiTimer::~GuiTimer() {
    stop();
}

void GuiTimer::start(Duration delay, Duration interval) {
    stop();
    _gui = _parent->gui();
    assert(_gui);
    _gui->_timers.push_back(this);
    _interval = interval;
    _deadline = _gui->time() + delay;
    _singleShot = false;
    _startPaintCount.reset();
}

void GuiTimer::startOnce(Duration delay) {
    start(delay, Duration());
    _singleShot = true;
}

void GuiTimer::startAfterPaint() {
    startOnce(Duration());
    _startPaintCount = _gui->paintCount();
}

void GuiTimer::stop() {
    if (_gui)
        std::erase(_gui->_timers, this);
    _gui = nullptr;
}

void GuiTimer::run(Duration now) {
    if (now < _deadline || _startPaintCount == _gui->paintCount())
        return;
    if (_singleShot) {
        stop();
    } else {
        _deadline = std::max(_deadline, now - _interval) + _interval; // Frames longer than the interval leave no backlog.
    }
    _timeout.emit(); // Can destroy the timer.
}
