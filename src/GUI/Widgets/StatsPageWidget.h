#pragma once

#include <array>
#include <deque>

#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"

#include "CharacterPageWidget.h"
#include "StatAreaWidget.h"

class Character;

/**
 * Page of the character screen with a character's stats. A right press on a stat describes it.
 */
class StatsPageWidget : public CharacterPageWidget {
 public:
    StatsPageWidget();
    virtual ~StatsPageWidget() override;

    /**
     * @param character                 Character whose stats the page shows, the way they are now.
     */
    void setCharacter(Character *character);

 private:
    /**
     * Row of the stats page, a name, and a value with its maximum around a slash in columns that line up between rows,
     * or a value right-aligned across them.
     */
    struct StatRow {
        Label name;
        Label value;
        Label slash;
        Label maximum;
        Label wide;
    };

 private:
    GridWidget _header;
    Label _title;
    Label _skillPoints;
    GridWidget _attributesGrid;
    GridWidget _vitalsGrid;
    GridWidget _conditionGrid;
    GridWidget _levelGrid;
    GridWidget _combatGrid;
    GridWidget _resistancesGrid;
    std::array<StatRow, 7> _attributes;
    std::array<StatRow, 3> _vitals;
    Label _condition;
    Label _quickSpell;
    std::array<StatRow, 3> _level; // Age, level and experience.
    std::array<StatRow, 4> _combat;
    std::array<StatRow, 6> _resistances;
    std::deque<StatAreaWidget> _statAreas; // Under the labels of each row. In a deque because the grids point to them.
};
