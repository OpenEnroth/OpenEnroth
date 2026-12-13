#pragma once

#include "GUI/GUIWindow.h"

class GUIWindow_QuickReference : public GUIWindow {
 public:
    GUIWindow_QuickReference();
    virtual ~GUIWindow_QuickReference() {}

    virtual void Update() override;
};
