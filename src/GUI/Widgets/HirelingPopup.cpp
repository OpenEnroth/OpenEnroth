#include "HirelingPopup.h"

#include <memory>
#include <optional>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/Toolkit/ImageWidget.h"

#include "Library/Color/ColorTable.h"

#include "Popup.h"

static constexpr int WIDTH = 400;

/**
 * Popup that tells what a hireling or a follower does for the party.
 */
class HirelingPopup : public Popup {
 public:
    explicit HirelingPopup(NPCData *npc);
};

HirelingPopup::HirelingPopup(NPCData *npc) : Popup(POPUP_OVER_VIEW) {
    GUIFont *arrus = assets->pFontArrus.get();

    std::string text;
    // TODO(captainurist): we need a saner check for baby dragon, comparing pointers here is questionable.
    if (npc == &pNPCStats->pNPCData[57]) {
        text = pNPCTopics[512].pText; // Baby dragon text.
    } else if (npc->profession != NPC_PROFESSION_NONE) {
        text = pNPCStats->pProfessions[npc->profession].pBenefits;
        if (text.empty())
            text = pNPCStats->pProfessions[npc->profession].pJoinText;
    }

    setFixedWidth(WIDTH);
    grid()->setColumn(0, {.minSize = 80});
    grid()->setColumn(1, {.stretch = 1});
    grid()->setColumnSpacing(8);
    grid()->setRowSpacing(6);
    ImageWidget *portrait = make<ImageWidget>(assets->getIcon(fmt::format("NPC{:03}", npc->portraitId)));
    Label *body = makeText(arrus, colorTable.White, BuildDialogueString(text, 0, npc));
    addChild(makeTitle(arrus, colorTable.PaleCanary, NameAndTitle(npc)), 0, 0, 1, 2);
    addChild(portrait, 1, 0);
    addChild(body, 1, 1);
    setAlignment(portrait, CELL_CENTER, CELL_START);
    setAlignment(body, CELL_FILL, CELL_START);
}

std::optional<PopupSubject> hirelingSubject(int slot) {
    if (isHirelingsBlockedOnMap(engine->_currentLoadedMapId))
        return std::nullopt;

    FlatHirelings hirelings;
    hirelings.Prepare();
    int index = pParty->hirelingScrollPosition + slot;
    if (index >= hirelings.Size())
        return std::nullopt;

    NPCData *npc = hirelings.Get(index);
    return PopupSubject{fmt::format("hireling {}", index), [npc] { return std::make_unique<HirelingPopup>(npc); }};
}
