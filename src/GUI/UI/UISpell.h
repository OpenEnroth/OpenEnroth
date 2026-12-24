#pragma once

#include <array>

#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/CharacterPortrait.h"
#include "GUI/UI/GameScreen/HirelingsRow.h"
#include "GUI/UI/GameScreen/WorldButton.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/GridPanel.h"

struct CastSpellInfo;

/**
 * Screen that waits for the target of a spell, over the game screen or a screen on it.
 */
class TargetedSpellUI : public GameScreenOverlay {
 public:
    /**
     * @param windowType                Type of the window.
     * @param spellInfo                 The spell that waits for its target.
     */
    TargetedSpellUI(WindowType windowType, CastSpellInfo *spellInfo);

    /**
     * Cancels the spell and closes the window. Over a screen on the game screen, like the character screen, it does the
     * `escape()` of that screen instead, and the spell waits on.
     */
    virtual void escape() override;

    CastSpellInfo *spellInfo() const {
        return _spellInfo;
    }

 private:
    CastSpellInfo *_spellInfo = nullptr;
};

/**
 * Screen that waits for a target in the game screen itself: something in the 3D view, a character or a hireling. It's
 * see-through, with buttons over what can be the target, and nothing else takes input under it.
 */
class GUIWindow_SpellTarget : public TargetedSpellUI {
 public:
    /**
     * @param spellInfo                 The spell that waits for its target. Its flags say what can be the target.
     */
    explicit GUIWindow_SpellTarget(CastSpellInfo *spellInfo);
    virtual ~GUIWindow_SpellTarget() override;

    virtual void prepareLayout(Sizei viewSize, int columnHeight) override;

 private:
    /**
     * @param pickTarget                Function that makes what's under the mouse the target if the spell takes it, for
     *                                  a click on the 3D view.
     */
    void targetView(void (*pickTarget)());

    void targetCharacters();
    void targetHirelings();

 private:
    WorldButton _view;
    std::array<CharacterPortrait, 4> _characters = {CharacterPortrait(0), CharacterPortrait(1), CharacterPortrait(2), CharacterPortrait(3)};
    GridPanel _info; // Has the hirelings where the game screen does.
    CanvasPanel _infoPanel;
    HirelingsRow _hirelings;
};
