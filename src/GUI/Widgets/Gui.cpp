#include "Gui.h"

#include <ranges>

#include "Widget.h"

static Gui *activeGui = nullptr;

Gui::~Gui() {
    if (activeGui == this)
        activeGui = nullptr;
}

Gui *Gui::active() {
    return activeGui;
}

void Gui::setActive(Gui *gui) {
    if (activeGui && activeGui != gui)
        activeGui->unplace();
    activeGui = gui;
}

void Gui::addWidget(Widget *widget) {
    _widgets.push_back(widget);
}

void Gui::layout(Sizei size) {
    prepareLayout(size);
    _root.layout(Recti(Pointi(0, 0), size));
    for (Widget *widget : _widgets)
        widget->placed();
    finishLayout();
}

void Gui::unplace() {
    for (Widget *widget : _widgets)
        widget->unplaced();
}

void Gui::paint() {
    for (Widget *widget : _widgets)
        if (widget->isVisible())
            widget->paint();
}

Widget *Gui::widgetAt(Pointi point) const {
    for (Widget *widget : std::views::reverse(_widgets))
        if (widget->isVisible() && widget->rect().contains(point))
            return widget;
    return nullptr;
}
