#include "CharacterPopup.h"

#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Conditions.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Spells/Spells.h"

#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"

#include "CharacterPortraitWidget.h"
#include "GameText.h"
#include "InterfaceColors.h"
#include "Popup.h"
#include "SpellRows.h"

static constexpr IndexedArray<Color, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> ui_game_character_record_playerbuff_colors = {
    {CHARACTER_BUFF_RESIST_AIR,         colorTable.Anakiwa},
    {CHARACTER_BUFF_BLESS,              colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_BODY,        colorTable.FlushOrange},
    {CHARACTER_BUFF_RESIST_EARTH,       colorTable.Gray},
    {CHARACTER_BUFF_FATE,               colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_FIRE,        colorTable.DarkOrange},
    {CHARACTER_BUFF_HAMMERHANDS,        colorTable.FlushOrange},
    {CHARACTER_BUFF_HASTE,              colorTable.DarkOrange},
    {CHARACTER_BUFF_HEROISM,            colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_MIND,        colorTable.PurplePink},
    {CHARACTER_BUFF_PAIN_REFLECTION,    colorTable.MoonRaker},
    {CHARACTER_BUFF_PRESERVATION,       colorTable.Mercury},
    {CHARACTER_BUFF_REGENERATION,       colorTable.FlushOrange},
    {CHARACTER_BUFF_SHIELD,             colorTable.Anakiwa},
    {CHARACTER_BUFF_STONESKIN,          colorTable.Gray},
    {CHARACTER_BUFF_ACCURACY,           colorTable.PaleCanary},
    {CHARACTER_BUFF_ENDURANCE,          colorTable.PaleCanary},
    {CHARACTER_BUFF_INTELLIGENCE,       colorTable.PaleCanary},
    {CHARACTER_BUFF_LUCK,               colorTable.PaleCanary},
    {CHARACTER_BUFF_STRENGTH,           colorTable.PaleCanary},
    {CHARACTER_BUFF_PERSONALITY,        colorTable.PaleCanary},
    {CHARACTER_BUFF_SPEED,              colorTable.PaleCanary},
    {CHARACTER_BUFF_RESIST_WATER,       colorTable.AzureRadiance},
    {CHARACTER_BUFF_WATER_WALK,         colorTable.AzureRadiance},
};

static constexpr int WIDTH = 400;

/**
 * Popup of a character of the party, with their health, mana, condition, quick spell and active spells.
 */
class CharacterPopup : public Popup {
 public:
    explicit CharacterPopup(int index);
};

//----- (0041D3B7) --------------------------------------------------------
CharacterPopup::CharacterPopup(int index) : Popup(POPUP_OVER_VIEW) {
    Character &character = pParty->pCharacters[index];
    GUIFont *arrus = assets->pFontArrus.get();

    setFixedWidth(WIDTH);
    grid()->setColumnMinimumWidth(0, 96);
    grid()->setColumnStretch(1, 1);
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

PopupSubject characterSubject(int index) {
    return {fmt::format("character {}", index), [index] { return std::make_unique<CharacterPopup>(index); }};
}
