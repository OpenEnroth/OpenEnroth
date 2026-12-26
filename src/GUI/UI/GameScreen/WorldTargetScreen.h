#pragma once

#include <array>

#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/GridWidget.h"

#include "CharacterButton.h"
#include "HirelingsWidget.h"
#include "SpellTargetScreen.h"
#include "ViewportClickWidget.h"

struct CastSpellInfo;

/**
 * Screen that waits for a target in the game screen itself: something in the 3D view, a character or a hireling. It's
 * see-through, with buttons over what can be the target, and nothing else takes input under it.
 */
class WorldTargetScreen : public SpellTargetScreen {
 public:
    /**
     * @param spellInfo                 The spell that waits for its target. Its flags say what can be the target.
     */
    explicit WorldTargetScreen(CastSpellInfo *spellInfo);
    virtual ~WorldTargetScreen() override;

    virtual void close() override;

 private:
    /**
     * @param pickTarget                Function that makes what's under the mouse the target if the spell takes it, for
     *                                  a click on the 3D view.
     */
    void targetView(void (*pickTarget)());

    void targetCharacters();
    void targetHirelings();

 private:
    ViewportClickWidget _view;
    CanvasWidget _band; // Over the status bar and the portraits.
    std::array<CharacterButton, 4> _characters = {CharacterButton(0), CharacterButton(1), CharacterButton(2), CharacterButton(3)};
    GridWidget _rows; // The rows of the default column, with the hirelings where the game screen has them.
    CanvasWidget _infoPanel;
    HirelingsWidget _hirelings;
};
