#pragma once
#include <array>

#include "GUI/UI/UIBooks.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/GridPanel.h"

struct GUIWindow_CalendarBook : public GUIWindow_Book {
    GUIWindow_CalendarBook();
    virtual ~GUIWindow_CalendarBook() {}

    virtual void updateWidgets() override;

 private:
    GridPanel _rows;
    std::array<Label, 6> _names;
    std::array<Label, 6> _colons;
    std::array<Label, 6> _values;
};
