#pragma once

#include "GUI/GUIWindow.h"

class GUIWindow_QuickReference : public GUIWindow {
 public:
    /**
     * @offset 0x4304E7 (part of `Game_EventLoop`)
     */
    GUIWindow_QuickReference();
    virtual ~GUIWindow_QuickReference() {}

    /**
     * @offset 0x41A57E
     */
    virtual void Update() override;
};
