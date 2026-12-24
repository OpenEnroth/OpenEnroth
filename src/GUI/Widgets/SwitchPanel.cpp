#include "SwitchPanel.h"

SwitchPanel::SwitchPanel() {
    setLayoutBox(&_switch);
}

SwitchPanel::~SwitchPanel() {
    detach();
}

void SwitchPanel::addChild(Widget *child) {
    appendChild(child);
    _switch.addChild(child->layoutBox());
}
