#pragma once
#include <array>

#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"

#include "BookScreen.h"

struct CalendarBookScreen : public BookScreen {
    CalendarBookScreen();
    virtual ~CalendarBookScreen() {}

 private:
    GridWidget _rows;
    std::array<Label, 6> _names;
    std::array<Label, 6> _colons;
    std::array<Label, 6> _values;
};
