#pragma once

#include "InGameScreen.h"

struct CastSpellInfo;

/**
 * Screen that waits for the target of a spell, over the game screen or a screen on it.
 */
class SpellTargetScreen : public InGameScreen {
 public:
    /**
     * @param spellInfo                 The spell that waits for its target.
     */
    explicit SpellTargetScreen(CastSpellInfo *spellInfo);

    /**
     * Closes the screen without casting the spell. Over another screen, like the character screen, it calls the
     * `escape()` of that one instead, and the spell keeps waiting.
     */
    virtual void escape() override;

    CastSpellInfo *spellInfo() const {
        return _spellInfo;
    }

 private:
    CastSpellInfo *_spellInfo = nullptr;
};
