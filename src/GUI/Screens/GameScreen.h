#pragma once

#include <vector>

#include "GUI/GUIEnums.h"
#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/ComposedImageWidget.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Toolkit/Shortcut.h"
#include "GUI/Toolkit/StackWidget.h"
#include "GUI/Widgets/GameBandWidget.h"
#include "GUI/Widgets/GameColumnWidget.h"
#include "GUI/Widgets/ViewportClickWidget.h"
#include "GUI/Widgets/ViewportIconsWidget.h"
#include "GUI/Widgets/ViewportWidget.h"
#include "GUI/Widgets/WorldShortcuts.h"

#include "Core/Time/Time.h"

#include "Library/Geometry/Margins.h"

#include "Screen.h"

class InGameScreen;

/**
 * The game screen, with the 3D view. It's shown while a game runs, see `setShown()`.
 *
 * It has a stack of pages in each of its three slots, which are the 3D view, the right column and the portraits' panel
 * on the band under the view. A screen over it puts pages into them, see `InGameScreen`. What such a page covers takes
 * no input when the page is modal, and isn't drawn when it's opaque.
 *
 * In an interface bigger than vanilla's, the frame grows around the 3D view.
 */
class GameScreen : public Screen {
 public:
    GameScreen();
    virtual ~GameScreen() override;

    /**
     * @param shown                     Whether a game runs. The screen takes no keys before one is loaded.
     */
    void setShown(bool shown);

    virtual void updateWidgets() override;

    /**
     * Opens the Esc menu.
     */
    virtual void escape() override;

    /**
     * Takes the art and the colors of the current skin, see `SetUserInterface()`. The screens over it take
     * theirs when they open.
     */
    void applySkin();

    /**
     * @return                          Whether any part of the world shows in the 3D view, so that it has to be drawn.
     */
    [[nodiscard]] bool isWorldShown() const;

    /**
     * @return                          The open in-game screens, topmost first.
     */
    [[nodiscard]] std::vector<InGameScreen *> inGameScreens() const;

    /**
     * @return                          The 3D view, its icons, and the pages of the screens over them.
     */
    [[nodiscard]] StackWidget *viewSlot() {
        return &_viewSlot;
    }

    /**
     * @return                          Button on the strips above and to the left of `viewSlot()`, for a screen that
     *                                  takes the clicks there. It does nothing by itself.
     */
    [[nodiscard]] Button *viewBorder() {
        return &_viewBorder;
    }

    /**
     * @return                          The default right column with the minimap, the hirelings, food and gold, the
     *                                  bookshelf and the four buttons, and the pages of the screens over it.
     */
    [[nodiscard]] StackWidget *columnSlot() {
        return &_columnSlot;
    }

    /**
     * @return                          The status bar and the portraits, 468 by 128 art pixels, and the pages of the
     *                                  screens over them. A screen usually has none there, so that the portraits and
     *                                  their keys work under it.
     */
    [[nodiscard]] StackWidget *bandSlot() {
        return _band.slot();
    }

    /**
     * Opens a book of the bookshelf in place of the screen shown, if any, or closes it when it's open.
     *
     * @param book                      The book.
     */
    void toggleBook(BookType book);

    /**
     * Opens the spellbook in place of the screen shown, if any, with its button shown pressed and a click, or closes it
     * when it's open. Does nothing while the party moves in turn-based mode, without an active character, and while the
     * active character recovers. Underwater it says that it can't, with an error sound.
     */
    void toggleSpellbook();

    /**
     * Opens the quick reference in place of the screen shown, if any, with its button shown pressed and a click, or
     * closes it when it's open.
     */
    void toggleQuickReference();

    /**
     * Has the status bar show the hint of the widget or the thing in the world that's under the mouse.
     */
    void updateStatusBarHint();

    /**
     * @return                          The panel in the middle of the 3D view, or the view itself when no screen shows
     *                                  one.
     */
    [[nodiscard]] const Widget *viewCenter() const;

    [[nodiscard]] Button *restButton() {
        return _column.rest();
    }

 private:
    /**
     * Does what a click on a portrait does. The character takes the item in the hand. Without one, or with a full pack,
     * the click goes to the topmost in-game screen, and in the world it makes the character active or opens the active
     * one's screen.
     *
     * @param index                     Index of the character.
     */
    void clickCharacter(int index);

    /**
     * Opens the rest screen, or says why the party can't rest.
     */
    void openRest();

    /**
     * Marks the pages of the view slot that show nothing of the world as opaque, and lets only the lowest panel over
     * the world dim it.
     */
    void updateViewPages();

 private:
    Time _bookFlashTime; // When the flashing tomes last turned on or off.
    bool _bookFlashOn = false;

    ComposedImageWidget _topStrip;
    ComposedImageWidget _leftStrip;
    Button _viewBorder;

    StackWidget _viewSlot;
    ViewportWidget _viewport;
    ViewportClickWidget _viewportClicks;
    ViewportIconsWidget _viewportIcons;

    StackWidget _columnSlot;
    GameColumnWidget _column;
    GameBandWidget _band;

    WorldShortcuts _worldShortcuts{&_viewport};
    Shortcut _quickLoad{page()};
    Shortcut _openMenu{&_viewport};
    Shortcut _openInventory{&_viewport};
    Shortcut _zoomInKey{&_viewport};
    Shortcut _zoomOutKey{&_viewport};
    Shortcut _nextCharacter{_band.panel()}; // Makes the next character active, or the previous one while the key that cycles back is held.
};

/**
 * What is around the 3D view in the interface, in art pixels. These are the strips, the right column and the band.
 */
inline constexpr Marginsi VIEW_MARGINS = {8, 8, GameColumnWidget::WIDTH, GameBandWidget::HEIGHT};

/**
 * @return                              The game screen, or null before it exists.
 */
[[nodiscard]] GameScreen *gameScreen();
