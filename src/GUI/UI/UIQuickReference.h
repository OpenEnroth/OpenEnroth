#pragma once

#include <array>

#include "GUI/UI/GameScreen/ScreenHotkeys.h"
#include "GUI/UI/GameScreen/GameScreenOverlay.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/Label.h"

/**
 * Table of the characters' main values over the 3D view.
 */
class GUIWindow_QuickReference : public GameScreenOverlay {
 public:
    GUIWindow_QuickReference();
    virtual ~GUIWindow_QuickReference() override;

    virtual void updateWidgets() override;

    /**
     * Closes the quick reference.
     */
    virtual void escape() override;

 private:
    static constexpr int ROW_COUNT = 14; // The names, then level to quick spell.

    GridPanel _table; // The headings in the first column, then a column for each character.
    std::array<Label, ROW_COUNT> _headings;
    std::array<std::array<Label, ROW_COUNT>, 4> _cells; // Per character.
    GridPanel _totals;
    Label _reputation;
    Label _fame;
    Button _exit;
    ScreenHotkeys _screenHotkeys{columnPage()};
};
