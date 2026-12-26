#include "PartySpellsPopup.h"

#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "Application/GameConfig.h"

#include "GUI/GUIWindow.h"

#include "Library/Color/ColorTable.h"

#include "Popup.h"
#include "SpellRows.h"

static constexpr int WIDTH = 400;

/**
 * Popup of the spells on the whole party, with the time they have left.
 */
class PartySpellsPopup : public Popup {
 public:
    PartySpellsPopup();
};

static constexpr IndexedArray<Color, PARTY_BUFF_FIRST, PARTY_BUFF_LAST> partyBuffColors = {
    {PARTY_BUFF_RESIST_AIR,             colorTable.Anakiwa},
    {PARTY_BUFF_RESIST_BODY,            colorTable.FlushOrange},
    {PARTY_BUFF_DAY_OF_GODS,            colorTable.PaleCanary},
    {PARTY_BUFF_DETECT_LIFE,            colorTable.Mercury},
    {PARTY_BUFF_RESIST_EARTH,           colorTable.Gray},
    {PARTY_BUFF_FEATHER_FALL,           colorTable.Anakiwa},
    {PARTY_BUFF_RESIST_FIRE,            colorTable.DarkOrange},
    {PARTY_BUFF_FLY,                    colorTable.Anakiwa},
    {PARTY_BUFF_HASTE,                  colorTable.DarkOrange},
    {PARTY_BUFF_HEROISM,                colorTable.Mercury},
    {PARTY_BUFF_IMMOLATION,             colorTable.DarkOrange},
    {PARTY_BUFF_INVISIBILITY,           colorTable.Anakiwa},
    {PARTY_BUFF_RESIST_MIND,            colorTable.PurplePink},
    {PARTY_BUFF_PROTECTION_FROM_MAGIC,  colorTable.FlushOrange},
    {PARTY_BUFF_SHIELD,                 colorTable.Anakiwa},
    {PARTY_BUFF_STONE_SKIN,             colorTable.Gray},
    {PARTY_BUFF_TORCHLIGHT,             colorTable.DarkOrange},
    {PARTY_BUFF_RESIST_WATER,           colorTable.AzureRadiance},
    {PARTY_BUFF_WATER_WALK,             colorTable.AzureRadiance},
    {PARTY_BUFF_WIZARD_EYE,             colorTable.Anakiwa}
};

//----- (0041D73D) --------------------------------------------------------
PartySpellsPopup::PartySpellsPopup() : Popup(POPUP_OVER_VIEW) {
    setFixedWidth(WIDTH);
    grid()->setRowSpacing(8);
    addChild(makeTitle(assets->pFontArrus.get(), colorTable.White, localization->str(LSTR_ACTIVE_PARTY_SPELLS)), 0, 0);

    GridWidget *spells = makeSpellGrid(this);
    for (PartyBuff i : pParty->pPartyBuffs.indices()) {
        SpellBuff &buff = pParty->pPartyBuffs[i];
        if (!buff.Active())
            continue;
        addSpellRow(this, spells, localization->partyBuffName(i), partyBuffColors[i], MakeDateTimeString(buff.GetExpireTime() - pParty->GetPlayingTime()));
        if (i == PARTY_BUFF_PROTECTION_FROM_MAGIC && engine->config->gameplay.ShowProtectionMagicPower.value())
            addSpellRow(this, spells, {}, colorTable.White, localization->format(LSTR_REMAINING_POWER, buff.power));
    }
    if (spells->grid()->rowCount() > 0) {
        addChild(spells, 1, 0);
    } else {
        addChild(makeTitle(assets->pFontComic.get(), colorTable.White, localization->str(LSTR_NONE)), 1, 0);
    }
}

PopupSubject partySpellsSubject() {
    return {"party spells", [] { return std::make_unique<PartySpellsPopup>(); }};
}
