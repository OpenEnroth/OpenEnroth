#pragma once

#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/CanvasPanel.h"

/**
 * The party's food and gold, right-aligned in the boxes of the right column's art, with the column's left edge at the
 * panel's.
 */
class FoodAndGoldCounters : public CanvasPanel {
 public:
    FoodAndGoldCounters();
    virtual ~FoodAndGoldCounters() override;

    void setFont(GUIFont *font);

    /**
     * Takes the current skin's text colors, see `SetUserInterface()`.
     */
    void applySkin();

    virtual void paint(Renderer *renderer) override;

 private:
    Label _food;
    Label _gold;
};
