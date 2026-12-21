#pragma once

#include <memory>
#include <string>
#include <utility>

#include "GUI/GUIWindow.h"

class PartyCreationGui;

bool PlayerCreation_Choose4Skills();

bool PartyCreationUI_Loop();

/**
 * Party creation: the 640x480 screen at the interface scale in the middle of the window.
 */
class GUIWindow_PartyCreation : public GUIWindow {
 public:
    GUIWindow_PartyCreation();
    virtual ~GUIWindow_PartyCreation() override;

    virtual void Update() override;
    virtual Gui *gui() override;

    /**
     * @return                          Index of the character whose column the keyboard is in.
     */
    [[nodiscard]] int selectedCharacter() const;

    /**
     * @param point                     Mouse position in the window.
     * @return                          Title and text of the popup that a right click there shows. The text is empty
     *                                  where it shows none.
     */
    [[nodiscard]] std::pair<std::string, std::string> popupAt(Pointi point) const;

 private:
    std::unique_ptr<PartyCreationGui> _gui;
};
