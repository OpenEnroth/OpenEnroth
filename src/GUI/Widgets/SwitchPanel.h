#pragma once

#include "Library/Layout/SwitchLayout.h"

#include "Panel.h"

/**
 * Panel that shows one of its children at a time, the one added last. Taking that one out shows the one added before
 * it again. The panel sets the visibility of its children, see `SwitchLayout`.
 */
class SwitchPanel : public Panel {
 public:
    SwitchPanel();
    virtual ~SwitchPanel() override;

    /**
     * @param child                     Widget to add and show.
     */
    void addChild(Widget *child);

 private:
    SwitchLayout _switch;
};
