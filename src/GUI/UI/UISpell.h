#pragma once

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
     */
    TargetedSpellUI(WindowType windowType, CastSpellInfo *spellInfo, CharacterInput characters = CHARACTERS_INACTIVE);

    CastSpellInfo *spellInfo() const {
        return _spellInfo;
    }

    void CreateButtonsTargetCharacters();

 private:
    CastSpellInfo *_spellInfo = nullptr;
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
