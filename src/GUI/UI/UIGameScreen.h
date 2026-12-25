#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "GUI/Screen.h"
#include "GUI/UI/GameScreen/CharacterSlot.h"
#include "GUI/UI/GameScreen/FoodAndGoldCounters.h"
#include "GUI/UI/GameScreen/GameViewport.h"
#include "GUI/UI/GameScreen/HirelingsRow.h"
#include "GUI/UI/GameScreen/MinimapCompass.h"
#include "GUI/UI/GameScreen/MinimapIcons.h"
#include "GUI/UI/GameScreen/MinimapView.h"
#include "GUI/UI/GameScreen/PartyBuffIcons.h"
#include "GUI/UI/GameScreen/ScreenColumn.h"
#include "GUI/UI/GameScreen/ViewPanel.h"
#include "GUI/UI/GameScreen/ViewportIcons.h"
#include "GUI/UI/GameScreen/WorldHotkeys.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ComposedPicture.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/HintArea.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/StackPanel.h"
#include "GUI/Widgets/WheelNotches.h"

#include "Core/Time/Time.h"

#include "Library/Layout/LayoutTrack.h"
#include "Library/Geometry/Point.h"

class GameScreenOverlay;
class GraphicsImage;

/**
 * The game screen, with the 3D view. It's shown while a game runs, see `setShown()`.
 *
 * It has three slots, each a stack: the 3D view, the right column and the portraits' panel on the band under the view.
 * A screen over it puts pages into them, see `GameScreenOverlay`. What such a page covers takes no input when the page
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
     * @return                          The screens over this one, topmost first.
     */
    [[nodiscard]] std::vector<GameScreenOverlay *> overlays() const;

    /**
     * @return                          The 3D view, its icons, and the pages of the screens over them.
     */
    [[nodiscard]] StackPanel *viewSlot() {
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
    [[nodiscard]] StackPanel *columnSlot() {
        return &_columnSlot;
    }

    /**
     * @return                          The status bar and the portraits, 468 by 128 art pixels, and the pages of the
     *                                  screens over them. A screen usually has none there, so that the portraits and
     *                                  their keys work under it.
     */
    [[nodiscard]] StackPanel *bandSlot() {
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
    void updateOverlays();

 private:
    Time _bookFlashTime; // When the flashing tomes last turned on or off.
    bool _bookFlashOn = false;

    ComposedPicture _topStrip;
    ComposedPicture _leftStrip;
    Button _viewBorder;

    StackPanel _viewSlot;
    GameViewport _viewport;
    ViewportIcons _viewportIcons;

    StackPanel _columnSlot;
    GridPanel _column; // The default column, of the panels below.
    ComposedPicture _minimapArt; // The column's art, a picture for each row of the grid.
    ComposedPicture _infoArt;
    ComposedPicture _stones;
    ComposedPicture _lowerArt;

    WheelNotches _wheelNotches;
    GridPanel _minimap; // The map under its frame, torchlight and wizard eye.
    MinimapView _minimapView;
    ComposedPicture _minimapFrame;
    HintArea _dateTime;
    MinimapIcons _minimapIcons;

    CanvasPanel _info; // The compass under the end of the minimap's frame, party buff icons, zoom buttons, hirelings.
    MinimapCompass _compass;
    ComposedPicture _minimapFrameEnd;
    PartyBuffIcons _buffIcons;
    CanvasPanel _zoomRow; // The zoom buttons, where the wheel zooms the minimap.
    Button _zoomIn;
    Button _zoomOut;
    HirelingsRow _hirelings;

    CanvasPanel _lower; // Food and gold, the bookshelf, the four buttons.
    FoodAndGoldCounters _counters;
    HintArea _foodHint;
    HintArea _goldHint;
    struct Tome {
        Button button; // Shows the tome pulled out while it flashes.
        Picture pulledOut; // The tome pulled out while its book is open, over the other tomes.
        const bool *flashes = nullptr; // Whether the tome flashes, or null for one that never does.
        BookType book = BOOK_NONE;
    };
    std::array<Tome, 5> _tomes;
    Button _castSpell;
    Button _rest;
    Button _quickReference;
    Button _gameSettings;

    GridPanel _band; // Keeps the portraits in its middle.
    ComposedPicture _bandLeft;
    ComposedPicture _bandCenter;
    ComposedPicture _bandRight;
    ComposedPicture _bandLeftEnd;
    ComposedPicture _bandRightEnd;
    StackPanel _bandSlot;
    CanvasPanel _bandPanel; // Status bar text and the four characters.
    Label _status;
    std::array<CharacterSlot, 4> _characters = {CharacterSlot(0), CharacterSlot(1), CharacterSlot(2), CharacterSlot(3)};
    WorldHotkeys _worldHotkeys{&_viewport};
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
