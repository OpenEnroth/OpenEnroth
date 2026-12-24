#include "SwitchPanel.h"

SwitchPanel::SwitchPanel() {
    setLayoutBox(&_switch);
}

SwitchPanel::~SwitchPanel() {
    detach();
}

void SwitchPanel::addPage(Widget *page) {
    appendChild(page);
    _switch.addChild(&page->layoutBox());
}
