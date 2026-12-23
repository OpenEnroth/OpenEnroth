#include "WidgetWindow.h"

#include <algorithm>
#include <iterator>
#include <vector>

#include "Gui.h"
#include "Widget.h"

WidgetWindow::~WidgetWindow() {
    if (_gui)
        _gui->removeWindow(this);
}

void WidgetWindow::setVisible(bool visible) {
    _visible = visible;
    if (_gui)
        _gui->notifyFocusChange();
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
