#pragma once

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/Label.h"

/**
 * The party's food and gold, right-aligned in the boxes of the right column's art, with the column's left edge at the
 * widget's.
 */
class FoodAndGoldWidget : public CanvasWidget {
 public:
    FoodAndGoldWidget();
    virtual ~FoodAndGoldWidget() override;

    void setFont(GUIFont *font);

    /**
     * Takes the current skin's text colors, see `SetUserInterface()`.
     */
    void applySkin();

 private:
    Label _food;
    Label _gold;
};
