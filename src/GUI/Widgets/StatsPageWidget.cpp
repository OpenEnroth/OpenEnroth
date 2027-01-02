#include "StatsPageWidget.h"

#include <array>
#include <cassert>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"
#include "Engine/Spells/Spells.h"

#include "GUI/GUIFont.h"

#include "InterfaceColors.h"

static constexpr Recti ATTRIBUTES_BOX = {12, 38, 232, 136};
static constexpr Recti VITALS_BOX = {12, 182, 232, 63};
static constexpr Recti CONDITION_BOX = {12, 252, 232, 50};
static constexpr Recti LEVEL_BOX = {255, 39, 193, 61};
static constexpr Recti COMBAT_BOX = {255, 109, 193, 81};
static constexpr Recti RESISTANCES_BOX = {255, 199, 193, 103};
static constexpr int COMBAT_SPACING = 16; // Between the combat names and their values.

StatsPageWidget::StatsPageWidget() : CharacterPageWidget(assets->getIcon("fr_stats")) {
    GUIFont *font = assets->pFontArrus.get();
    int pitch = font->GetHeight() - 2;

    StatAreaWidget *classArea = &_statAreas.emplace_back(STAT_CLASS); // Behind the rest of the page, a right press beside the other stats describes the class.
    classArea->setFixedSize({460, 344});
    addChild(classArea, {0, 0});
    _header.setBackgroundTransparentForMouseEvents(true);
    _header.setFixedSize({HEADER_BOX.w - 2 * TEXT_INSET, HEADER_BOX.h});
    _header.grid()->setColumnStretch(0, 1);
    _header.grid()->setColumnSpacing(8);
    _header.addChild(&_statAreas.emplace_back(STAT_SKILL_POINTS), 0, 1);
    _header.addChild(&_title, 0, 0);
    _header.addChild(&_skillPoints, 0, 1);
    for (Label *label : {&_title, &_skillPoints}) {
        label->setFont(font);
        label->setFixedHeight(HEADER_BOX.h);
    }
    _title.setColor(ui_character_header_text_color);
    _title.setTruncated(true);
    _skillPoints.setId("CharacterScreen_SkillPoints");
    addChild(&_header, {HEADER_BOX.x + TEXT_INSET, HEADER_BOX.y});

    // Each box is a grid of rows on the font's pitch, centered between two rows that stretch. The values, the slashes
    // and the maximums are in columns as wide as their widest text, so that the slashes line up.
    auto setUpGrid = [&](GridWidget *grid, const Recti &box, int rows) {
        grid->setBackgroundTransparentForMouseEvents(true);
        grid->layout()->setMargins({TEXT_INSET, 0, TEXT_INSET, 0});
        grid->grid()->setRowStretch(0, 1);
        grid->grid()->setRowStretch(rows + 1, 1);
        addChild(grid, box);
    };
    auto addStatAreas = [&](GridWidget *grid, int columns, std::initializer_list<CharacterStat> stats) {
        for (int row = 1; CharacterStat stat : stats) {
            StatAreaWidget *area = &_statAreas.emplace_back(stat);
            area->setId(fmt::format("CharacterScreen_StatArea{}", std::to_underlying(stat)));
            grid->addChild(area, row++, 0, 1, columns);
        }
    };
    auto setUpRows = [&](GridWidget *grid, const Recti &box, std::span<StatRow> rows, std::initializer_list<CharacterStat> stats) {
        assert(rows.size() == stats.size());
        setUpGrid(grid, box, rows.size());
        grid->grid()->setColumnStretch(0, 1);
        addStatAreas(grid, 4, stats);
        for (int i = 0; i < rows.size(); i++) {
            StatRow &row = rows[i];
            for (Label *label : {&row.name, &row.value, &row.slash, &row.maximum, &row.wide}) {
                label->setFont(font);
                label->setFixedHeight(pitch);
            }
            row.value.setId(fmt::format("CharacterScreen_Stat{}", std::to_underlying(stats.begin()[i])));
            row.maximum.setId(fmt::format("CharacterScreen_StatMaximum{}", std::to_underlying(stats.begin()[i])));
            row.value.setAlignment(LABEL_ALIGN_RIGHT);
            row.wide.setAlignment(LABEL_ALIGN_RIGHT);
            grid->addChild(&row.name, i + 1, 0);
            grid->addChild(&row.value, i + 1, 1);
            grid->addChild(&row.slash, i + 1, 2);
            grid->addChild(&row.maximum, i + 1, 3);
            grid->addChild(&row.wide, i + 1, 0, 1, 4);
        }
    };
    setUpRows(&_attributesGrid, ATTRIBUTES_BOX, _attributes, {STAT_MIGHT, STAT_INTELLIGENCE, STAT_PERSONALITY, STAT_ENDURANCE, STAT_ACCURACY, STAT_SPEED, STAT_LUCK});
    setUpRows(&_vitalsGrid, VITALS_BOX, _vitals, {STAT_HIT_POINTS, STAT_SPELL_POINTS, STAT_ARMOR_CLASS});
    setUpRows(&_levelGrid, LEVEL_BOX, _level, {STAT_AGE, STAT_LEVEL, STAT_EXPERIENCE});
    setUpRows(&_resistancesGrid, RESISTANCES_BOX, _resistances, {STAT_RESIST_FIRE, STAT_RESIST_AIR, STAT_RESIST_WATER, STAT_RESIST_EARTH, STAT_RESIST_MIND, STAT_RESIST_BODY});

    // The combat values aren't pairs, they start after the longest name.
    setUpGrid(&_combatGrid, COMBAT_BOX, _combat.size());
    _combatGrid.grid()->setColumnStretch(1, 1);
    _combatGrid.grid()->setColumnSpacing(COMBAT_SPACING);
    addStatAreas(&_combatGrid, 2, {STAT_ATTACK_BONUS, STAT_ATTACK_DAMAGE, STAT_SHOOT_BONUS, STAT_SHOOT_DAMAGE});
    for (int i = 0; i < _combat.size(); i++) {
        for (Label *label : {&_combat[i].name, &_combat[i].value}) {
            label->setFont(font);
            label->setFixedHeight(pitch);
        }
        _combatGrid.addChild(&_combat[i].name, i + 1, 0);
        _combatGrid.addChild(&_combat[i].value, i + 1, 1);
    }

    setUpGrid(&_conditionGrid, CONDITION_BOX, 2);
    addStatAreas(&_conditionGrid, 1, {STAT_CONDITION, STAT_QUICK_SPELL});
    for (Label *label : {&_condition, &_quickSpell}) {
        label->setFont(font);
        label->setFixedSize({CONDITION_BOX.w - 2 * TEXT_INSET, pitch});
        label->setTruncated(true);
    }
    _conditionGrid.addChild(&_condition, 1, 0);
    _conditionGrid.addChild(&_quickSpell, 2, 0);
}

StatsPageWidget::~StatsPageWidget() = default;

void StatsPageWidget::setCharacter(Character *character) {
    _title.setText(NameAndTitle(character->name, character->classType));
    _skillPoints.setText(skillPointsText(*character));

    auto setPair = [](StatRow &row, LstrId name, int current, int maximum) {
        row.name.setText(std::string(localization->str(name)));
        row.value.setColor(UI_GetHealthManaAndOtherQualitiesStringColor(current, maximum));
        row.value.setText(std::to_string(current));
        row.slash.setText(" / ");
        row.maximum.setText(std::to_string(maximum));
        row.wide.setText("");
    };
    auto setWide = [](StatRow &row, LstrId name, Color color, std::string text) {
        row.name.setText(std::string(localization->str(name)));
        row.value.setText("");
        row.slash.setText("");
        row.maximum.setText("");
        row.wide.setColor(color);
        row.wide.setText(std::move(text));
    };

    setPair(_attributes[0], LSTR_MIGHT, character->GetActualMight(), character->GetBaseMight());
    setPair(_attributes[1], LSTR_INTELLECT, character->GetActualIntelligence(), character->GetBaseIntelligence());
    setPair(_attributes[2], LSTR_PERSONALITY, character->GetActualPersonality(), character->GetBasePersonality());
    setPair(_attributes[3], LSTR_ENDURANCE, character->GetActualEndurance(), character->GetBaseEndurance());
    setPair(_attributes[4], LSTR_ACCURACY, character->GetActualAccuracy(), character->GetBaseAccuracy());
    setPair(_attributes[5], LSTR_SPEED, character->GetActualSpeed(), character->GetBaseSpeed());
    setPair(_attributes[6], LSTR_LUCK, character->GetActualLuck(), character->GetBaseLuck());
    setPair(_vitals[0], LSTR_HIT_POINTS, character->health, character->GetMaxHealth());
    setPair(_vitals[1], LSTR_SPELL_POINTS, character->mana, character->GetMaxMana());
    setPair(_vitals[2], LSTR_ARMOR_CLASS, character->GetActualAC(), character->GetBaseAC());

    Condition condition = character->GetMajorConditionIdx();
    _condition.setText(fmt::format("{}: {::}{}", localization->str(LSTR_CONDITION), GetConditionDrawColor(condition).tag(),
                                   localization->characterConditionName(condition)));
    std::string spellName(localization->str(LSTR_NONE));
    if (character->uQuickSpell != SPELL_NONE)
        spellName = pSpellStats->pInfos[character->uQuickSpell].pShortName;
    _quickSpell.setText(fmt::format("{}: {}", localization->str(LSTR_QUICK_SPELL), spellName));

    setPair(_level[0], LSTR_AGE, character->GetActualAge(), character->GetBaseAge());
    setPair(_level[1], LSTR_LEVEL, character->GetActualLevel(), character->GetBaseLevel());
    setWide(_level[2], character->experience <= 9999999 ? LSTR_EXPERIENCE : LSTR_EXP, character->GetExperienceDisplayColor(),
            std::to_string(character->experience));

    std::array<std::pair<LstrId, std::string>, 4> combat = {{
        {LSTR_ATTACK, fmt::format("{:+}", character->GetActualAttack(false))},
        {LSTR_DAMAGE, character->GetMeleeDamageString()},
        {LSTR_SHOOT, fmt::format("{:+}", character->GetRangedAttack())},
        {LSTR_DAMAGE, character->GetRangedDamageString()},
    }};
    for (int i = 0; i < combat.size(); i++) {
        _combat[i].name.setText(std::string(localization->str(combat[i].first)));
        _combat[i].value.setText(combat[i].second);
    }

    std::array<std::pair<LstrId, DamageType>, 6> resistances = {{
        {LSTR_FIRE, DAMAGE_FIRE}, {LSTR_AIR, DAMAGE_AIR}, {LSTR_WATER, DAMAGE_WATER},
        {LSTR_EARTH, DAMAGE_EARTH}, {LSTR_MIND, DAMAGE_MIND}, {LSTR_BODY, DAMAGE_BODY},
    }};
    for (int i = 0; i < resistances.size(); i++) {
        auto [name, damageType] = resistances[i];
        Attribute resistance = *resistanceForDamageType(damageType);
        int current = character->GetActualResistance(resistance);
        int maximum = character->GetBaseResistance(resistance);
        if (character->isImmuneTo(damageType)) {
            setWide(_resistances[i], name, UI_GetHealthManaAndOtherQualitiesStringColor(current, maximum),
                    std::string(localization->str(LSTR_IMMUNE)));
        } else {
            setPair(_resistances[i], name, current, maximum);
        }
    }
}
