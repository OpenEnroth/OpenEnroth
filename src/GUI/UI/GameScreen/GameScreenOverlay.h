#pragma once

#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/ViewPanel.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/GridPanel.h"

class ScreenColumn;

/**
 * Screen over the game screen. It puts `page()` into the view slot, with its panel in the middle of the 3D view, and a
 * page into the column slot, see `GameScreen`. Both are modal, so that the world, the buttons of the default column and
 * their keys don't act under the screen. The portraits and their keys do.
 */
class GameScreenOverlay : public GUIWindow {
 public:
    GameScreenOverlay();
    virtual ~GameScreenOverlay() override;

    virtual void close() override;

    /**
     * @return                          What `page()` shows over the 3D view.
     */
    [[nodiscard]] ViewPanel *viewPanel() {
        return &_viewPanel;
    }

    [[nodiscard]] const ViewPanel *viewPanel() const {
        return &_viewPanel;
    }

 protected:
    /**
     * @return                          Panel of the screen in the middle of the 3D view, see `ViewPanel::center()`.
     */
    [[nodiscard]] CanvasPanel *view() {
        return _viewPanel.center();
    }

    /**
     * @return                          Panel that fills the 3D view under `view()`, see `ViewPanel::around()`.
     */
    [[nodiscard]] GridPanel *world() {
        return _viewPanel.around();
    }

    /**
     * @return                          The page in the column slot, over the default column, and see-through unless
     *                                  `setColumn()` is called.
     */
    [[nodiscard]] GridPanel *columnPage() {
        return &_columnPage;
    }

    /**
     * Shows a right column of the screen's own in place of the default one.
     *
     * @param column                    Column to show.
     */
    void setColumn(ScreenColumn *column);

    /**
     * Shows a panel of the screen's over the one with food, gold, the bookshelf and the four buttons, at its size.
     * Vanilla has that one at (468, 314).
     *
     * @param panel                     Panel to show.
     */
    void setLowerPanel(CanvasPanel *panel);

 private:
    ViewPanel _viewPanel;
    GridPanel _columnPage;
};
