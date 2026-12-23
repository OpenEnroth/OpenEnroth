#include "SaveSlotList.h"

bool SaveSlotList::keyPressEvent(const WidgetKeyEvent &event) {
    return !event.isTextInput && ListPanel::keyPressEvent(event);
}

bool SaveSlotList::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    return false;
}
