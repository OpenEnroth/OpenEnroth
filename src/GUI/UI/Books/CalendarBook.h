#pragma once
#include <array>

#include "GUI/UI/UIBooks.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/GridWidget.h"

struct CalendarBookScreen : public BookScreen {
    CalendarBookScreen();
    virtual ~CalendarBookScreen() {}

 private:
    GridWidget _rows;
    std::array<Label, 6> _names;
    std::array<Label, 6> _colons;
    std::array<Label, 6> _values;
};
