#pragma once

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Widgets/ViewPanelWidget.h"

#include "Screen.h"

class RightColumnWidget;

/**
 * Screen over the game screen. It puts `page()` into the view slot, with its panel in the middle of the 3D view, and a
 * page into the column slot, see `GameScreen`. Both are modal, so that the world, the buttons of the default column and
 * their keys don't act under the screen. The portraits and their keys do.
 */
class InGameScreen : public Screen {
 public:
    InGameScreen();
    virtual ~InGameScreen() override;

    virtual void close() override;
    virtual void escape() override = 0;

    /**
     * Called for a click on a character's portrait, or a press of their key, while the screen is the topmost one. An
     * item can be in the hand then, if the character's pack is full. The base class makes the character active.
     *
     * @param index                     Index of the character.
     */
    virtual void characterClicked(int index);

    /**
     * @return                          What `page()` shows over the 3D view.
     */
    [[nodiscard]] ViewPanelWidget *viewPanel() {
        return &_viewPanel;
    }

    [[nodiscard]] const ViewPanelWidget *viewPanel() const {
        return &_viewPanel;
    }

 protected:
    /**
     * @return                          Panel of the screen in the middle of the 3D view, see
     *                                  `ViewPanelWidget::center()`.
     */
    [[nodiscard]] CanvasWidget *view() {
        return _viewPanel.center();
    }

    /**
     * @return                          Grid that fills the 3D view under `view()`, see `ViewPanelWidget::around()`.
     */
    [[nodiscard]] GridWidget *aroundView() {
        return _viewPanel.around();
    }

    /**
     * @return                          The page in the column slot, over the default column, and see-through unless
     *                                  `setColumn()` is called.
     */
    [[nodiscard]] GridWidget *columnPage() {
        return &_columnPage;
    }

    /**
     * Shows a right column of the screen's own in place of the default one.
     *
     * @param column                    Column to show.
     */
    void setColumn(RightColumnWidget *column);

    /**
     * Shows a panel over the one with food, gold, the bookshelf and the four buttons, and gives it that one's size.
     * Vanilla has it at (468, 314).
     *
     * @param panel                     Panel to show.
     */
    void setLowerPanel(CanvasWidget *panel);

 private:
    ViewPanelWidget _viewPanel;
    GridWidget _columnPage;
};
