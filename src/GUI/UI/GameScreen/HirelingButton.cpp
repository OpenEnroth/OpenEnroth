#include "HirelingButton.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/Tables/IconFrameTable.h"

#include "GUI/GUIWindow.h"

/**
 * @param slot                          0 or 1, counted from the hireling scroll position.
 * @param position                      Top left corner of the portrait.
 */
//----- (00491F87) --------------------------------------------------------
static void drawHireling(int slot, Pointi position) {
    if (isHirelingsBlockedOnMap(engine->_currentLoadedMapId))
        return;

    FlatHirelings buf;
    buf.Prepare();
    int i = pParty->hirelingScrollPosition + slot;
    if (i >= buf.Size())
        return;

    render->DrawQuad2D(assets->getIcon(fmt::format("NPC{:03}", buf.Get(i)->portraitId)), position);

    // Dark sacrifice animation.
    if (!buf.IsFollower(i) && buf.GetSacrificeStatus(i)->inProgress) {
        render->DrawQuad2D(
            pIconsFrameTable->animationFrame(pIconsFrameTable->animationId("spell96"), buf.GetSacrificeStatus(i)->elapsedTime),
            position);
    }
}

HirelingButton::HirelingButton(int slot) : _slot(slot) {
    setId(fmt::format("Game_Hireling{}", slot + 1));
    setMessage(slot == 0 ? UIMSG_StartHireling1Dialogue : UIMSG_StartHireling2Dialogue);
    setAction(slot == 0 ? INPUT_ACTION_SELECT_NPC_1 : INPUT_ACTION_SELECT_NPC_2);
    setSize({64, 74});
}

void HirelingButton::paint() {
    drawHireling(_slot, rect().topLeft() + Pointi(-2, 3)); // The portraits sit a little off their buttons.
    Button::paint();
}
