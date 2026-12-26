#pragma once

#include <array>

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/WheelNotches.h"

#include "HirelingButton.h"

/**
 * Where the hirelings are in the panel under the minimap.
 */
inline constexpr Pointi HIRELINGS_POSITION = {0, 19};

/**
 * The portraits of two hirelings, with the arrows that scroll them. The mouse wheel scrolls them too.
 */
class HirelingsWidget : public CanvasWidget {
 public:
    HirelingsWidget();
    virtual ~HirelingsWidget() override;

    /**
     * @param slot                      0 or 1, counted from the hireling scroll position.
     * @return                          Button with the hireling's portrait. It does nothing by itself.
     */
    [[nodiscard]] HirelingButton *button(int slot) {
        return &_buttons[slot];
    }

    [[nodiscard]] const HirelingButton *button(int slot) const {
        return &_buttons[slot];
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
    std::array<HirelingButton, 2> _buttons = {HirelingButton(0), HirelingButton(1)};
    Button _left;
    Button _right;
    WheelNotches _wheelNotches;
};
