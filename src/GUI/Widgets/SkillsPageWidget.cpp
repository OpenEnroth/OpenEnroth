#include "SkillsPageWidget.h"

#include <array>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"

#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"

#include "InterfaceColors.h"
#include "SkillPopup.h"

static constexpr Color UPGRADEABLE_COLOR = colorTable.BoltBlue;
static constexpr Color DEFAULT_COLOR = colorTable.Red;
static constexpr Recti LEFT_BOX = {12, 38, 211, 264};
static constexpr Recti RIGHT_BOX = {235, 38, 213, 264};

SkillsPageWidget::SkillsPageWidget() : CharacterPageWidget(assets->getIcon("fr_skill")) {
    GUIFont *font = assets->pFontArrus.get();

    _skillPointsArea.setFixedSize(HEADER_BOX.size());
    addChild(&_skillPointsArea, HEADER_BOX.topLeft());
    addHeaderLabel(&_title, LABEL_ALIGN_LEFT);
    addHeaderLabel(&_skillPoints, LABEL_ALIGN_RIGHT);

    std::array<LstrId, 4> groupNames = {LSTR_WEAPONS, LSTR_MAGIC, LSTR_ARMOR, LSTR_MISC};
    std::array<std::initializer_list<Skill>, 4> skillsInGroups = {allWeaponSkills(), allMagicSkills(), allArmorSkills(), allMiscSkills()};
    for (int i = 0; i < 4; i++) {
        const Recti &box = i < 2 ? LEFT_BOX : RIGHT_BOX;
        GridWidget &skills = _grids[i / 2];
        if (i % 2 == 0) {
            skills.setFixedWidth(box.w - 2 * TEXT_INSET);
            skills.grid()->setColumnStretch(0, 1);
            addChild(&skills, {box.x + TEXT_INSET, 2 * assets->pFontLucida->GetHeight() + 5});
        } else {
            skills.grid()->setRowMinimumHeight(skills.grid()->rowCount(), assets->pFontLucida->GetHeight() - 7); // Between the two groups.
        }

        // A row for each skill of the group, or one for "None". A row takes no room while it's hidden.
        auto addCell = [&skills](Label *label, GUIFont *font, LabelAlignment alignment, int row) {
            label->setFont(font);
            label->setAlignment(alignment);
            label->setStacked(true);
            skills.addChild(label, row, 0);
        };
        int row = skills.grid()->rowCount();
        addCell(&_groupNames[i], font, LABEL_ALIGN_LEFT, row);
        addCell(&_groupLevels[i], font, LABEL_ALIGN_RIGHT, row);
        addCell(&_noSkills[i], assets->pFontLucida.get(), LABEL_ALIGN_LEFT, row + 1);
        _groupNames[i].setColor(ui_character_header_text_color);
        _groupLevels[i].setColor(ui_character_header_text_color);
        _groupNames[i].setText(std::string(localization->str(groupNames[i])));
        _groupLevels[i].setText(std::string(localization->str(LSTR_LEVEL)));
        _noSkills[i].setText(std::string(localization->str(LSTR_NONE)));
        for (Skill skill : skillsInGroups[i]) {
            SkillRow &skillRow = _rows.emplace_back();
            skillRow.skill = skill;
            skillRow.group = i;
            skillRow.button.setId(fmt::format("CharacterScreen_Skill{}", std::to_underlying(skill)));
            skillRow.button.clicked().connect(this, [this, skill] { _skillClicked.emit(skill); });
            skillRow.button.setHintFunction([this, skill] { return raiseHint(skill); });
            skillRow.button.setPopup([this, skill] { return skillSubject(*_character, skill); });
            row = skills.grid()->rowCount();
            skills.addChild(&skillRow.button, row, 0);
            addCell(&skillRow.name, assets->pFontLucida.get(), LABEL_ALIGN_LEFT, row);
            addCell(&skillRow.level, assets->pFontLucida.get(), LABEL_ALIGN_RIGHT, row);
        }
    }
}

SkillsPageWidget::~SkillsPageWidget() = default;

void SkillsPageWidget::setCharacter(const Character *character) {
    _character = character;
    _title.setText(fmt::format("{} {::}{}", localization->str(LSTR_SKILLS_FOR), ui_character_header_text_color.tag(), character->name));
    _skillPoints.setText(skillPointsText(*character));

    std::array<bool, 4> hasSkills = {}; // In each group.
    for (SkillRow &row : _rows) {
        Skill skill = row.skill;
        int level = character->getSkillValue(skill).level();
        for (Widget *widget : std::initializer_list<Widget *>{&row.button, &row.name, &row.level})
            widget->setVisible(level > 0);
        if (level == 0)
            continue;
        hasSkills[row.group] = true;

        Mastery mastery = character->getSkillValue(skill).mastery();
        bool investable = skills_max_level[skill] != 1;

        Color color = colorTable.White;
        Color masteryColor = ui_character_header_text_color;
        if (character->uSkillPoints > level && investable)
            color = UPGRADEABLE_COLOR;
        if (row.button.isHovered()) {
            if (character->uSkillPoints > level && skills_max_level[skill] > level && investable) {
                color = ui_character_bonus_text_color;
            } else {
                color = DEFAULT_COLOR;
            }
            masteryColor = color;
        }

        std::string name(localization->skillName(skill));
        if (mastery != MASTERY_NOVICE)
            name = fmt::format("{} {::}{}", name, masteryColor.tag(), localization->masteryName(mastery));
        row.name.setColor(color);
        row.name.setText(std::move(name));
        row.level.setColor(color);
        row.level.setText(investable || mastery != MASTERY_NOVICE ? std::to_string(level) : "-");
    }
    for (size_t i = 0; i < _noSkills.size(); i++)
        _noSkills[i].setVisible(!hasSkills[i]);
}

std::string SkillsPageWidget::raiseHint(Skill skill) const {
    int level = _character->getSkillValue(skill).level();
    int requiredSkillPoints = level + 1;
    if (skills_max_level[skill] <= level)
        return std::string(localization->str(LSTR_YOU_HAVE_ALREADY_MASTERED_THIS_SKILL));
    if (_character->uSkillPoints < requiredSkillPoints)
        return localization->format(LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, requiredSkillPoints - _character->uSkillPoints);
    return localization->format(LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, requiredSkillPoints);
}
