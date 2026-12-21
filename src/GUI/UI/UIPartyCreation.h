#pragma once

#include <memory>
#include <string>
#include <utility>

#include "Engine/Objects/CharacterEnums.h"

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

    [[nodiscard]] virtual bool takesEscape() const override {
        return true;
    }

    /**
     * Cancels party creation, while Escape is enabled.
     */
    virtual void escape() override;

    /**
     * @return                          Index of the character whose column the keyboard is in.
     */
    [[nodiscard]] int selectedCharacter() const;

    /**
     * Moves the keyboard to a character's column, keeping its row.
     *
     * @param characterIndex            The character.
     */
    void setSelectedCharacter(int characterIndex);

    /**
     * @return                          The stat whose row the keyboard is in.
     */
    [[nodiscard]] Attribute selectedAttribute() const;

    /**
     * Makes party creation end with the party at the end of the frame, unless it's cancelled in the same frame.
     */
    void accept() {
        _accepted = true;
    }
    [[nodiscard]] bool isAccepted() const {
        return _accepted;
    }

    /**
     * Makes party creation end without a party at the end of the frame.
     */
    void cancel() {
        _cancelled = true;
    }
    [[nodiscard]] bool isCancelled() const {
        return _cancelled;
    }

    /**
     * @param point                     Mouse position in the window.
     * @return                          Title and text of the popup that a right click there shows. The text is empty
     *                                  where it shows none.
     */
    [[nodiscard]] std::pair<std::string, std::string> popupAt(Pointi point) const;

 private:
    std::unique_ptr<PartyCreationGui> _gui;
    bool _accepted = false;
    bool _cancelled = false;
};
