#pragma once

#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/ScreenColumn.h"
#include "GUI/UI/GameScreen/ViewPanel.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/GridPanel.h"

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
     * @return                          The screen's own right column, which covers the default one from the first call
     *                                  on.
     */
    [[nodiscard]] ScreenColumn *column();

    /**
     * @return                          The page in the column slot, see-through until `column()` is called. Its first
     *                                  row takes what the second one leaves.
     */
    [[nodiscard]] GridPanel *columnPage() {
        return &_columnPage;
    }

    /**
     * @return                          Panel over the one with food, gold, the bookshelf and the four buttons, at
     *                                  its size and with points of its art, which vanilla has at (468, 314). It goes
     *                                  on the screen with the first call.
     */
    [[nodiscard]] CanvasPanel *lower();

    /**
     * @return                          Page over the status bar and the portraits, see `GameScreen::bandSlot()`, which
     *                                  vanilla has at (0, 352). It goes on the screen with the first call. It isn't
     *                                  modal, and only its children take the mouse.
     */
    [[nodiscard]] CanvasPanel *band();

 private:
    ViewPanel _viewPanel;
    GridPanel _columnPage;
    ScreenColumn _column;
    CanvasPanel _lower;
    CanvasPanel _band;
};
