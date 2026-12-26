#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIFont.h"
#include "GUI/Widgets/InterfaceColors.h"

#include "Library/Color/ColorTable.h"

#include "OpenScreens.h"

#include "QuickReferenceScreen.h"

static constexpr Color ui_character_bonus_text_color_neg = colorTable.Red;

std::shared_ptr<GraphicsImage> ui_game_quickref_background;

static void closeQuickReference() {
    PlayButtonClickSound();
    onEscape();
}

QuickReferenceScreen::QuickReferenceScreen() {
    // 004304E7 Game_EventLoop --- part
    gameTimer->setPaused(true);
    setScreenType(SCREEN_QUICK_REFERENCE);

    if (!ui_game_quickref_background)
        ui_game_quickref_background = assets->getIcon("quikref");
    view()->setBackground(ui_game_quickref_background);

    _table.grid()->setColumn(0, {.minSize = 67});
    for (int i = 0; i < _cells.size(); i++)
        _table.grid()->setColumn(i + 1, {.minSize = 94});
    _table.grid()->setRow(0, {.minSize = 29}); // The names are on the top line of the art, the other rows start under it.
    for (int row = 1; row < ROW_COUNT; row++)
        _table.grid()->setRow(row, {.minSize = assets->pFontArrus->GetHeight() + 1});
    view()->addChild(&_table, {14, 10});

    auto addCell = [this](Label *label, int row, int column, int width) {
        label->setFont(assets->pFontArrus.get());
        label->setFixedWidth(width);
        label->setTruncated(true);
        _table.addChild(label, row, column);
        _table.setAlignment(label, CELL_START, CELL_START);
    };

    std::array<LstrId, ROW_COUNT> headings = {
        LSTR_NAME, LSTR_LEVEL, LSTR_CLASS, LSTR_HP, LSTR_SP, LSTR_AC, LSTR_ATTACK, LSTR_DMG, LSTR_SHOOT, LSTR_DMG,
        LSTR_SKILLS, LSTR_POINTS, LSTR_COND, LSTR_QSPELL
    };
    for (int row = 0; row < ROW_COUNT; row++) {
        _headings[row].setText(localization->str(headings[row]));
        addCell(&_headings[row], row, 0, 60);
    }

    for (int i = 0; i < _cells.size(); i++)
        for (int row = 0; row < ROW_COUNT; row++)
            addCell(&_cells[i][row], row, i + 1, 84);

    _reputation.setFont(assets->pFontArrus.get());
    _fame.setFont(assets->pFontArrus.get());
    _totals.setFixedWidth(352);
    _totals.grid()->setColumn(0, {.stretch = 1});
    _totals.addChild(&_reputation, 0, 0);
    _totals.addChild(&_fame, 0, 1);
    view()->addChild(&_totals, {15, 315}); // In the dark box of the art, 4 pixels from its ends.

    _exit.setId("QuickReference_Exit");
    _exit.clicked().connect(this, &QuickReferenceScreen::escape);
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setFixedSize({75, 33});
    view()->addChild(&_exit, {383, 308});
    updateWidgets();
}

QuickReferenceScreen::~QuickReferenceScreen() = default;

void QuickReferenceScreen::updateWidgets() {
    for (int i = 0; i < _cells.size(); i++) {
        Character &character = pParty->pCharacters[i];
        std::array<Label, ROW_COUNT> &cells = _cells[i];
        auto set = [&cells](int row, std::string text, Color color) {
            cells[row].setText(std::move(text));
            cells[row].setColor(color);
        };

        Color levelColor = character.GetActualLevel() <= character.GetBaseLevel() ? character.GetExperienceDisplayColor() : ui_character_bonus_text_color;
        std::string quickSpell = character.uQuickSpell != SPELL_NONE ? pSpellStats->pInfos[character.uQuickSpell].pShortName : localization->str(LSTR_NONE);

        set(0, character.name, ui_character_header_text_color);
        set(1, fmt::format("{}", character.GetActualLevel()), levelColor);
        set(2, localization->expand(localization->className(character.classType)), colorTable.White);
        set(3, fmt::format("{}", character.health), UI_GetHealthManaAndOtherQualitiesStringColor(character.health, character.GetMaxHealth()));
        set(4, fmt::format("{}", character.mana), UI_GetHealthManaAndOtherQualitiesStringColor(character.mana, character.GetMaxMana()));
        set(5, fmt::format("{}", character.GetActualAC()), UI_GetHealthManaAndOtherQualitiesStringColor(character.GetActualAC(), character.GetBaseAC()));
        set(6, fmt::format("{:+}", character.GetActualAttack(false)), colorTable.White);
        set(7, character.GetMeleeDamageString(), colorTable.White);
        set(8, fmt::format("{:+}", character.GetRangedAttack()), colorTable.White);
        set(9, character.GetRangedDamageString(), colorTable.White);
        set(10, fmt::format("{}", character.visibleSkillCount()), colorTable.White);
        set(11, fmt::format("{}", character.uSkillPoints), character.uSkillPoints ? ui_character_bonus_text_color : ui_character_default_text_color);
        set(12, localization->characterConditionName(character.GetMajorConditionIdx()), GetConditionDrawColor(character.GetMajorConditionIdx()));
        set(13, quickSpell, colorTable.White);
    }

    Color reputationColor = ui_character_bonus_text_color;
    if (pParty->GetPartyReputation() >= 0)
        reputationColor = pParty->GetPartyReputation() <= 5 ? ui_character_default_text_color : ui_character_bonus_text_color_neg;
    _reputation.setText(fmt::format("{}: {::}{}\f00000", localization->str(LSTR_REPUTATION), reputationColor.tag(),
                                    GetReputationString(pParty->GetPartyReputation())));

    _fame.setText(fmt::format("{}: {}", localization->str(LSTR_FAME), pParty->fame()));
}

void QuickReferenceScreen::escape() {
    closeQuickReference();
}
