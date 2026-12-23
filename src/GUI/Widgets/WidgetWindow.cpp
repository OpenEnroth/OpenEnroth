#include "WidgetWindow.h"

#include <algorithm>
#include <iterator>
#include <vector>

#include "Library/Signals/DeferredCalls.h"

#include "Gui.h"
#include "Widget.h"

WidgetWindow::~WidgetWindow() {
    if (_gui)
        _gui->removeWindow(this);
}

void WidgetWindow::setVisible(bool visible) {
    if (_visible == visible)
        return;
    _visible = visible;
    if (!_gui)
        return;
    _gui->root().invalidate();
    _gui->notifyFocusChange();
}

void WidgetWindow::paint() {
    for (Widget *widget : _rootWidgets)
        if (widget->isVisible())
            widget->paint();
}

bool WidgetWindow::keyPressEvent(const WidgetKeyEvent &event) {
    if (event.isAutoRepeat || !event.matches(INPUT_ACTION_ESCAPE))
        return false;
    defer([this] { escape(); }, DEFERRED_CALL_INPUT);
    return true;
}

static void appendWidgetTree(Widget *widget, std::vector<Widget *> *result) {
    result->push_back(widget);
    for (Widget *child : widget->children())
        appendWidgetTree(child, result);
}

std::vector<Widget *> WidgetWindow::widgets() const {
    std::vector<Widget *> result;
    for (Widget *widget : _rootWidgets)
        appendWidgetTree(widget, &result);
    return result;
}

std::vector<Shortcut *> WidgetWindow::shortcuts() const {
    std::vector<Shortcut *> result = _shortcuts;
    for (Widget *widget : widgets())
        std::ranges::copy(widget->shortcuts(), std::back_inserter(result));
    return result;
}
