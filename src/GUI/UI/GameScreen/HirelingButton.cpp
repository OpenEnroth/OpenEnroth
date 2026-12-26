#include "HirelingButton.h"

#include <memory>
#include <optional>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/Tables/IconFrameTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/Popups/HirelingPopup.h"

//----- (00491F87) --------------------------------------------------------
static void drawHireling(int slot, const ArtScale &art) {
    if (isHirelingsBlockedOnMap(engine->_currentLoadedMapId))
        return;

    FlatHirelings buf;
    buf.Prepare();
    int i = pParty->hirelingScrollPosition + slot;
    if (i >= buf.Size())
        return;

    std::shared_ptr<GraphicsImage> portrait = assets->getIcon(fmt::format("NPC{:03}", buf.Get(i)->portraitId));
    render->DrawQuad2D(portrait, art.rect(Pointi(), portrait->size()));

    // Dark sacrifice animation.
    if (!buf.IsFollower(i) && buf.GetSacrificeStatus(i)->inProgress) {
        std::shared_ptr<GraphicsImage> frame = pIconsFrameTable->animationFrame(pIconsFrameTable->animationId("spell96"), buf.GetSacrificeStatus(i)->elapsedTime);
        render->DrawQuad2D(frame, art.rect(Pointi(), frame->size()));
    }
}

HirelingButton::HirelingButton(int slot) : _slot(slot) {
    setId(fmt::format("Game_Hireling{}", slot + 1));
    setActions({slot == 0 ? INPUT_ACTION_SELECT_NPC_1 : INPUT_ACTION_SELECT_NPC_2});
    setFixedSize({64, 74});
}

std::optional<PopupSubject> HirelingButton::popupSubjectAt(Pointi point) {
    return hirelingSubject(_slot);
}

void HirelingButton::paint(Renderer *renderer) {
    drawHireling(_slot, art().translated({-2, 3})); // The portraits sit a little off their buttons.
    Button::paint(renderer);
}
