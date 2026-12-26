#include "PartyPopups.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Application/GameConfig.h"

#include "Engine/AssetsManager.h"
#include "Engine/Conditions.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/Spells/Spells.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/CharacterPortraitWidget.h"
#include "GUI/UI/Popups/Popup.h"
#include "GUI/Widgets/ImageWidget.h"

#include "Library/Color/ColorTable.h"

static constexpr int WIDTH = 400;

/**
 * Popup of a character of the party: health, mana, condition, quick spell and active spells.
 */
class CharacterPopup : public Popup {
 public:
    /**
     * @param index                     Index of the character.
     */
    explicit CharacterPopup(int index);
};

/**
 * Popup of the spells on the whole party, with the time they have left.
 */
class PartySpellsPopup : public Popup {
 public:
    PartySpellsPopup();
};

/**
 * Popup that tells what a hireling or a follower does for the party.
 */
class HirelingPopup : public Popup {
 public:
    explicit HirelingPopup(NPCData *npc);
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

/**
 * Adds a row at the bottom of a grid for a spell that's active, with a value in the second column.
 *
 * @param popup                         Popup that owns the row's labels.
 * @param grid                          Grid of the popup, with two columns.
 * @param name                          Name of the spell.
 * @param color                         Color of the name.
 * @param value                         Time that the spell has left, or another value.
 */
static void addSpellRow(Popup *popup, GridWidget *grid, std::string name, Color color, std::string value) {
    GUIFont *font = assets->pFontComic.get();
    int row = grid->grid()->rowCount();
    Label *valueLabel = popup->makeLabel(font, colorTable.White, std::move(value));
    grid->addChild(popup->makeLabel(font, color, std::move(name)), row, 0);
    grid->addChild(valueLabel, row, 1);
    grid->setAlignment(valueLabel, CELL_END, CELL_FILL);
}

/**
 * Makes the grid of a popup that `addSpellRow()` fills.
 *
 * @param popup                         Popup that owns the grid.
 * @return                              The grid, indented on both sides.
 */
static GridWidget *makeSpellGrid(Popup *popup) {
    GridWidget *result = popup->make<GridWidget>();
    result->layout()->setMargins({40, 0, 8, 0});
    result->grid()->setColumn(1, {.stretch = 1});
    return result;
}

//----- (0041D3B7) --------------------------------------------------------
CharacterPopup::CharacterPopup(int index) : Popup(POPUP_OVER_VIEW) {
    Character &character = pParty->pCharacters[index];
    GUIFont *arrus = assets->pFontArrus.get();

    setFixedWidth(WIDTH);
    grid()->setColumn(0, {.minSize = 96});
    grid()->setColumn(1, {.stretch = 1});
    grid()->setColumnSpacing(12);
    grid()->setRowSpacing(6);

    CharacterPortraitWidget *face = make<CharacterPortraitWidget>(index);
    addChild(face, 0, 0);
    setAlignment(face, CELL_CENTER, CELL_CENTER);

    auto points = [](LstrId name, int current, int maximum) {
        return fmt::format("{} : {::}{}\f00000 / {}", localization->str(name),
                           UI_GetHealthManaAndOtherQualitiesStringColor(current, maximum).tag(), current, maximum);
    };
    GridWidget *lines = make<GridWidget>();
    Condition condition = character.GetMajorConditionIdx();
    for (std::string text : {
             fmt::format("{::}{}", ui_character_header_text_color.tag(), NameAndTitle(character.name, character.classType)),
             points(LSTR_HIT_POINTS, character.health, character.GetMaxHealth()),
             points(LSTR_SPELL_POINTS, character.mana, character.GetMaxMana()),
             fmt::format("{}: {::}{}", localization->str(LSTR_CONDITION), GetConditionDrawColor(condition).tag(), localization->characterConditionName(condition)),
             fmt::format("{}: {}", localization->str(LSTR_QUICK_SPELL), character.uQuickSpell != SPELL_NONE ? pSpellStats->pInfos[character.uQuickSpell].pShortName : localization->str(LSTR_NONE))})
        lines->addChild(makeText(arrus, colorTable.White, std::move(text)), lines->grid()->rowCount(), 0);
    addChild(lines, 0, 1);

    GridWidget *spells = makeSpellGrid(this);
    for (CharacterBuff buff : character.pCharacterBuffs.indices()) {
        if (character.pCharacterBuffs[buff].Active()) {
            addSpellRow(this, spells, localization->characterBuffName(buff), ui_game_character_record_playerbuff_colors[buff],
                        MakeDateTimeString(character.pCharacterBuffs[buff].GetExpireTime() - pParty->GetPlayingTime()));
        }
    }
    bool hasSpells = spells->grid()->rowCount() > 0;
    addChild(makeText(arrus, colorTable.White, localization->format(LSTR_ACTIVE_SPELLS_S, hasSpells ? "" : localization->str(LSTR_NONE))), 1, 0, 1, 2);
    addChild(spells, 2, 0, 1, 2);
}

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

PopupSubject characterSubject(int index) {
    return {fmt::format("character {}", index), [index] { return std::make_unique<CharacterPopup>(index); }};
}

PopupSubject partySpellsSubject() {
    return {"party spells", [] { return std::make_unique<PartySpellsPopup>(); }};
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
