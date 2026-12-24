#pragma once

#include <array>

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/WheelNotches.h"

#include "HirelingButton.h"

/**
 * Where the row is in the panel under the minimap.
 */
inline constexpr Pointi HIRELINGS_POSITION = {0, 19};

/**
 * The portraits of two hirelings, with the arrows that scroll them. The mouse wheel scrolls them too.
 */
class HirelingsRow : public CanvasPanel {
 public:
    HirelingsRow();
    virtual ~HirelingsRow() override;

    /**
     * @param slot                      0 or 1, counted from the hireling scroll position.
     * @return                          The portrait, a button that does nothing by itself.
     */
    [[nodiscard]] HirelingButton *portrait(int slot) {
        return &_portraits[slot];
    }

    [[nodiscard]] const HirelingButton *portrait(int slot) const {
        return &_portraits[slot];
    }

    /**
     * Takes the arrows' art of the current skin, see `SetUserInterface()`.
     */
    void applySkin();

 protected:
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    void scrollLeft();
    void scrollRight();

 private:
    std::array<HirelingButton, 2> _portraits = {HirelingButton(0), HirelingButton(1)};
    Button _left;
    Button _right;
    WheelNotches _wheelNotches;
};
