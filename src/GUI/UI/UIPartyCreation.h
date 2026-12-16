#pragma once

#include <memory>

#include "GUI/GUIWindow.h"

class PartyCreationGui;

bool PlayerCreation_Choose4Skills();

bool PartyCreationUI_Loop();

/**
 * Party creation: the 640x480 screen at the interface scale in the middle of the window, with the sky at the top of its
 * art running across the whole width of the window.
 */
class GUIWindow_PartyCreation : public GUIWindow {
 public:
    GUIWindow_PartyCreation();
    virtual ~GUIWindow_PartyCreation() override;

    virtual void Update() override;
    virtual Gui *gui() override;

    /**
     * @return                          Top left corner of the 640x480 screen in units, the origin of its vanilla
     *                                  coordinates.
     */
    [[nodiscard]] Pointi screenOrigin() const;

 private:
    std::unique_ptr<PartyCreationGui> _gui;
};
