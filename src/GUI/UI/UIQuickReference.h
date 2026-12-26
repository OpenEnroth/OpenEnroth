#pragma once

#include <array>

#include "GUI/UI/GameScreen/SharedShortcuts.h"
#include "GUI/UI/GameScreen/InGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/GridWidget.h"
#include "GUI/Widgets/Label.h"

/**
 * Table of the characters' main values over the 3D view.
 */
class QuickReferenceScreen : public InGameScreen {
 public:
    QuickReferenceScreen();
    virtual ~QuickReferenceScreen() override;

    virtual void updateWidgets() override;

    virtual void escape() override;

 private:
    static constexpr int ROW_COUNT = 14; // The names, then level to quick spell.

    GridWidget _table; // The headings in the first column, then a column for each character.
    std::array<Label, ROW_COUNT> _headings;
    std::array<std::array<Label, ROW_COUNT>, 4> _cells; // Per character.
    GridWidget _totals;
    Label _reputation;
    Label _fame;
    Button _exit;
    SharedShortcuts _sharedShortcuts{columnPage()};
};
