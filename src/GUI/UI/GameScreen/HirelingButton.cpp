#include "HirelingButton.h"

#include "GUI/GUIWindow.h"

HirelingButton::HirelingButton(int slot) : _slot(slot) {
    setId(fmt::format("Game_Hireling{}", slot + 1));
    setMessage(slot == 0 ? UIMSG_StartHireling1Dialogue : UIMSG_StartHireling2Dialogue);
    setAction(slot == 0 ? INPUT_ACTION_SELECT_NPC_1 : INPUT_ACTION_SELECT_NPC_2);
    setSize({64, 74});
}

void HirelingButton::paint() {
    GameUI_DrawHireling(_slot, rect().topLeft() + Pointi(-2, 3)); // The portraits sit a little off their buttons.
    Button::paint();
}
