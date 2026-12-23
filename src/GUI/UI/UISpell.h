#pragma once

#include <array>
#include <string>

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"

struct CastSpellInfo;

/**
 * Window that waits for the target of a spell, over the game screen or a screen on it.
 */
class TargetedSpellUI : public GameScreenOverlay {
 public:
    /**
     * @param windowType                Type of the window.
     * @param spellInfo                 The spell that waits for its target.
     * @param characters                Whether the characters on the band take the mouse while the window is open.
     * @param hirelings                 Which controls of the panel with the hirelings take the mouse while the window
     *                                  is open.
     */
    TargetedSpellUI(WindowType windowType, CastSpellInfo *spellInfo, CharacterInput characters = CHARACTERS_INACTIVE,
                    HirelingInput hirelings = HIRELINGS_INACTIVE);

    /**
     * Cancels the spell and closes the window. Over a screen on the game screen, like the character screen, it does the
     * `escape()` of that screen instead, and the spell waits on.
     */
    virtual void escape() override;

    CastSpellInfo *spellInfo() const {
        return _spellInfo;
    }

 protected:
    /**
     * Puts a button over each character's portrait that makes the character the target.
     */
    void targetCharacters();

    /**
     * Puts a button over the 3D view that makes what is under the mouse the target.
     *
     * @param pickTarget                Function the button calls, which makes what is under the mouse the target if
     *                                  the spell takes it.
     */
    void targetView(void (*pickTarget)());

    /**
     * Puts buttons over the hirelings' portraits that make the hireling the target.
     */
    void targetHirelings();

 private:
    CastSpellInfo *_spellInfo = nullptr;
    std::array<OvalButton, 4> _characters;
    Button _view;
    std::array<Button, 2> _hirelings;
};

class TargetedSpellUI_Hirelings : public TargetedSpellUI {
 public:
    explicit TargetedSpellUI_Hirelings(CastSpellInfo *spellInfo);
};

class TargetedSpellUI_Character : public TargetedSpellUI {
 public:
    explicit TargetedSpellUI_Character(CastSpellInfo *spellInfo);
};

class TargetedSpellUI_Actor : public TargetedSpellUI {
 public:
    explicit TargetedSpellUI_Actor(CastSpellInfo *spellInfo);
};

class TargetedSpellUI_ActorOrCharacter : public TargetedSpellUI {
 public:
    explicit TargetedSpellUI_ActorOrCharacter(CastSpellInfo *spellInfo);
};

class TargetedSpellUI_Telekinesis : public TargetedSpellUI {
 public:
    explicit TargetedSpellUI_Telekinesis(CastSpellInfo *spellInfo);
};
