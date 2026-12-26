#include "PartyBuffsWidget.h"

#include <array>
#include <memory>
#include <optional>

#include "Engine/Graphics/AtlasLayout.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/Popups/PartyPopups.h"
#include "GUI/UI/UIGame.h"

static constexpr Recti ICONS_AREA(8, 110, 161, 61); // In the info panel.
static constexpr std::array<Pointi, 14> BUFF_ICON_POSITIONS = {{ // In the info panel.
    {9, 117},
    {29, 117},
    {54, 117},
    {74, 117},
    {96, 117},
    {113, 117},
    {146, 117},
    {9, 149},
    {29, 149},
    {54, 149},
    {74, 149},
    {96, 149},
    {121, 149},
    {144, 149}
}};

static constexpr std::array<uint8_t, 14> pPartySpellbuffsUI_smthns = {
    {14, 1, 10, 4, 7, 2, 9, 3, 6, 15, 8, 3, 12, 0}};

static constexpr std::array<PartyBuff, 14> spellBuffsAtRightPanel = {
    {PARTY_BUFF_FEATHER_FALL, PARTY_BUFF_RESIST_FIRE, PARTY_BUFF_RESIST_AIR,
     PARTY_BUFF_RESIST_WATER, PARTY_BUFF_RESIST_MIND, PARTY_BUFF_RESIST_EARTH,
     PARTY_BUFF_RESIST_BODY, PARTY_BUFF_HEROISM, PARTY_BUFF_HASTE,
     PARTY_BUFF_SHIELD, PARTY_BUFF_STONE_SKIN, PARTY_BUFF_PROTECTION_FROM_MAGIC,
     PARTY_BUFF_IMMOLATION, PARTY_BUFF_DAY_OF_GODS}};

std::optional<PopupSubject> PartyBuffsWidget::popupSubjectAt(Pointi point) {
    return partySpellsSubject();
}

bool PartyBuffsWidget::hitTest(Pointi point) const {
    return art().rect(ICONS_AREA).contains(point);
}

//----- (0044162D) --------------------------------------------------------
void PartyBuffsWidget::paint(Renderer *renderer) {
    for (int i = 0; i < spellBuffsAtRightPanel.size(); ++i) {
        if (pParty->pPartyBuffs[spellBuffsAtRightPanel[i]].Active()) {
            std::shared_ptr<GraphicsImage> icon = party_buff_icons[i];
            AtlasLayout layout({16, 8}, {icon->width() / 16, icon->height() / 8});
            int frame = (animTimer->time().realtimeMilliseconds() / 20 + 20 * pPartySpellbuffsUI_smthns[i]) % 126;
            renderer->DrawQuad2D(icon, layout[frame], art().rect(BUFF_ICON_POSITIONS[i], layout[frame].size()));
        }
    }
}
