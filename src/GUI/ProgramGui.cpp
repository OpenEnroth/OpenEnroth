#include "ProgramGui.h"

static Gui *programGui = nullptr;
static PopupFilter *programPopupFilter = nullptr;

Gui *gui() {
    return programGui;
}

void setGui(Gui *gui) {
    programGui = gui;
}

PopupFilter *popupFilter() {
    return programPopupFilter;
}

void setPopupFilter(PopupFilter *popupFilter) {
    programPopupFilter = popupFilter;
}
