#pragma once

#include <array>
#include <deque>
#include <string>

#include "Engine/Objects/CharacterEnums.h"

#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"

#include "Library/Signals/Signal.h"

#include "CharacterPageWidget.h"
#include "PopupButton.h"
#include "StatAreaWidget.h"

class Character;

/**
 * Page of the character screen with a character's skills. A right press on a skill describes it.
 */
class SkillsPageWidget : public CharacterPageWidget {
 public:
    SkillsPageWidget();
    virtual ~SkillsPageWidget() override;

    /**
     * @param character                 Character whose skills the page shows, the way they are now.
     * @offset 0x419719
     */
    void setCharacter(const Character *character);

    /**
     * @return                          Signal of a click on a skill.
     */
    [[nodiscard]] Signal<Skill> &skillClicked() {
        return _skillClicked;
    }

 private:
    /**
     * Row of the skills page, a button over the skill's name and level.
     */
    struct SkillRow {
        Skill skill = SKILL_INVALID;
        int group = 0; // Weapons, magic, armor or misc.
        PopupButton button;
        Label name;
        Label level;
    };

    /**
     * @param skill                     Skill under the mouse.
     * @return                          What raising the skill costs the character, or why they can't.
     */
    [[nodiscard]] std::string raiseHint(Skill skill) const;

 private:
    const Character *_character = nullptr;
    Label _title;
    Label _skillPoints;
    StatAreaWidget _skillPointsArea{STAT_SKILL_POINTS};
    std::array<Label, 4> _groupNames;
    std::array<Label, 4> _groupLevels;
    std::array<Label, 4> _noSkills;
    std::array<GridWidget, 2> _grids; // Weapons and magic, armor and misc.
    std::deque<SkillRow> _rows; // Of every skill, the widgets in it can't move.
    Signal<Skill> _skillClicked;
};
