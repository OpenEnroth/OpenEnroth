#pragma once

#include <memory>

#include "GUI/GUIWindow.h"

class GraphicsImage;

bool PlayerCreation_Choose4Skills();
bool PartyCreationUI_Loop();

class GUIWindow_PartyCreation : public GUIWindow {
 public:
    /**
     * @offset 0x49695A
     */
    GUIWindow_PartyCreation();
    virtual ~GUIWindow_PartyCreation();

    /**
     * @offset 0x495B39
     */
    virtual void Update() override;

 protected:
    std::shared_ptr<GraphicsImage> main_menu_background;
    std::unique_ptr<GUIFont> ui_partycreation_font;
};
