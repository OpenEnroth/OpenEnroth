#pragma once

#include "GUI/Widgets/ListPanel.h"

/**
 * The saves in the save or the load menu. A name that's being typed gets the keys and not the list, also the Enter that
 * confirms the name, and the menu's shortcuts get them before the list.
 */
class SaveSlotList : public ListPanel {
 public:
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;
};
