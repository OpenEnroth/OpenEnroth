#pragma once

#include "Library/Layout/SwitchLayout.h"

#include "Panel.h"

/**
 * Panel that shows one of its children at a time, the page added last. Taking that page out shows the one added before
 * it again. The panel sets the visibility of its pages, see `SwitchLayout`.
 */
class SwitchPanel : public Panel {
 public:
    SwitchPanel();
    virtual ~SwitchPanel() override;

    /**
     * @param page                      Page to add and show.
     */
    void addPage(Widget *page);

 private:
    SwitchLayout _switch;
};
