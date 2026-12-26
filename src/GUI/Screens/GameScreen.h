#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ComposedImageWidget.h"
#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Toolkit/Shortcut.h"
#include "GUI/Toolkit/StackWidget.h"
#include "GUI/Toolkit/WheelNotches.h"
#include "GUI/Widgets/CharacterWidget.h"
#include "GUI/Widgets/FoodAndGoldWidget.h"
#include "GUI/Widgets/HirelingsWidget.h"
#include "GUI/Widgets/MinimapCompassWidget.h"
#include "GUI/Widgets/MinimapIconsWidget.h"
#include "GUI/Widgets/MinimapWidget.h"
#include "GUI/Widgets/PartyBuffsWidget.h"
#include "GUI/Widgets/RightColumnWidget.h"
#include "GUI/Widgets/ViewPanelWidget.h"
#include "GUI/Widgets/ViewportClickWidget.h"
#include "GUI/Widgets/ViewportIconsWidget.h"
#include "GUI/Widgets/ViewportWidget.h"
#include "GUI/Widgets/WorldShortcuts.h"

#include "Core/Time/Time.h"

#include "Library/Geometry/Point.h"
#include "Library/Layout/LayoutTrack.h"

#include "Screen.h"

class InGameScreen;
class GraphicsImage;

/**
 * The game screen, with the 3D view. It's shown while a game runs, see `setShown()`.
 *
 * It has three slots, each a stack: the 3D view, the right column and the portraits' panel on the band under the view.
 * A screen over it puts pages into them, see `InGameScreen`. What such a page covers takes no input when the page
 * is modal, and isn't drawn when it's opaque.
 *
 * In an interface bigger than vanilla's, the frame grows around the 3D view: the top and left strips repeat, the
 * minimap grows by courses of stones, flagstones take what is left of the right column, and the portraits stay centered
 * on a band of slab with bays. The pieces of the vanilla frame are panels with their controls where the art has them.
 */
class GameScreen : public Screen {
 public:
    GameScreen();
    virtual ~GameScreen() override;

    /**
     * @param shown                     Whether a game runs. The screen takes no keys before one is loaded.
     */
    void setShown(bool shown);

    [[nodiscard]] virtual std::vector<Screen *> innerScreens() const override;
    virtual void updateWidgets() override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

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
        return &_bandSlot;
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
     * @return                          The panel in the middle of the 3D view, or the view itself when no screen shows
     *                                  one.
     */
    [[nodiscard]] const Widget *viewCenter() const;

    [[nodiscard]] Button *restButton() {
        return &_rest;
    }

 private:
    void zoomIn();
    void zoomOut();

    /**
     * Opens the rest screen, or says why the party can't rest.
     */
    void openRest();

    /**
     * Opens the Esc menu with a click, for its button.
     */
    void openGameMenu();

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
    GridWidget _column; // The default column, of the panels below.
    ComposedImageWidget _minimapArt; // The column's art, a picture for each row of the grid.
    ComposedImageWidget _infoArt;
    ComposedImageWidget _stones;
    ComposedImageWidget _lowerArt;

    WheelNotches _wheelNotches;
    GridWidget _minimapPanel; // The map under its frame, torchlight and wizard eye.
    MinimapWidget _minimap;
    ComposedImageWidget _minimapFrame;
    Widget _dateTime; // Over the map, for its hint.
    MinimapIconsWidget _minimapIcons;

    CanvasWidget _info; // The compass under the end of the minimap's frame, party buff icons, zoom buttons, hirelings.
    MinimapCompassWidget _compass;
    ComposedImageWidget _minimapFrameEnd;
    PartyBuffsWidget _buffs;
    CanvasWidget _zoomRow; // The zoom buttons, where the wheel zooms the minimap.
    Button _zoomIn;
    Button _zoomOut;
    HirelingsWidget _hirelings;

    CanvasWidget _lower; // Food and gold, the bookshelf, the four buttons.
    FoodAndGoldWidget _foodAndGold;
    Widget _foodHint; // Where the numbers are, for their hints.
    Widget _goldHint;
    struct Tome {
        Button button; // Shows the tome pulled out while it flashes.
        ImageWidget pulledOut; // The tome pulled out while its book is open, over the other tomes.
        const bool *flashes = nullptr; // Whether the tome flashes, or null for one that never does.
        BookType book = BOOK_NONE;
    };
    std::array<Tome, 5> _tomes;
    Button _castSpell;
    Button _rest;
    Button _quickReference;
    Button _gameSettings;

    GridWidget _band; // Keeps the portraits in its middle.
    ComposedImageWidget _bandLeft;
    ComposedImageWidget _bandCenter;
    ComposedImageWidget _bandRight;
    ComposedImageWidget _bandLeftEnd;
    ComposedImageWidget _bandRightEnd;
    StackWidget _bandSlot;
    CanvasWidget _bandPanel; // Status bar text and the four characters.
    Label _status;
    std::array<CharacterWidget, 4> _characters = {CharacterWidget(0), CharacterWidget(1), CharacterWidget(2), CharacterWidget(3)};
    WorldShortcuts _worldShortcuts{&_viewport};
    Shortcut _quickLoad{page()};
    Shortcut _openMenu{&_viewport};
    Shortcut _openInventory{&_viewport};
    Shortcut _zoomInKey{&_viewport};
    Shortcut _zoomOutKey{&_viewport};
    Shortcut _nextCharacter{&_bandPanel}; // Makes the next character active, or the previous one while the key that cycles back is held.
};

/**
 * What is around the 3D view in the interface, in art pixels: the strips, the right column and the band.
 */
inline constexpr Marginsi VIEW_MARGINS = {8, 8, 172, 128};

inline constexpr LayoutTrack MINIMAP_ROW = {.minSize = 130, .maxSize = 130 + 4 * 55, .stretch = 1, .step = 55}; // With more courses it would dwarf the column.
inline constexpr LayoutTrack INFO_ROW = {.minSize = 184, .maxSize = 184};
inline constexpr LayoutTrack SHELF_ROW = {.minSize = 166, .maxSize = 166};

/**
 * Rows of the default right column: the minimap, which grows by courses of the stones around it, the panel with the
 * party's spells and the hirelings, flagstones for what's left, and the panel with the bookshelf.
 */
inline constexpr std::array<LayoutTrack, 4> COLUMN_ROWS = {{MINIMAP_ROW, INFO_ROW, {}, SHELF_ROW}};

/**
 * @return                              The game screen, or null before it exists.
 */
[[nodiscard]] GameScreen *gameScreen();

void GameUI_WritePointedObjectStatusString();

extern bool bFlashHistoryBook;
extern bool bFlashAutonotesBook;
extern bool bFlashQuestBook;
