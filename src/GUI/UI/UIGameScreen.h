#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/CharacterSlot.h"
#include "GUI/UI/GameScreen/FoodAndGoldCounters.h"
#include "GUI/UI/GameScreen/GameViewport.h"
#include "GUI/UI/GameScreen/HirelingsRow.h"
#include "GUI/UI/GameScreen/HudPanel.h"
#include "GUI/UI/GameScreen/MinimapCompass.h"
#include "GUI/UI/GameScreen/MinimapIcons.h"
#include "GUI/UI/GameScreen/MinimapView.h"
#include "GUI/UI/GameScreen/PartyBuffIcons.h"
#include "GUI/UI/GameScreen/ScreenColumn.h"
#include "GUI/UI/GameScreen/ViewPanel.h"
#include "GUI/UI/GameScreen/ViewportIcons.h"
#include "GUI/UI/GameScreen/WorldHotkeys.h"
#include "GUI/UI/PopupBox.h"
#include "GUI/UI/UIPopup.h"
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

class GameScreenOverlay;
class GraphicsImage;

/**
 * Game screen, the primary window. It's shown while a game runs, see `setShown()`.
 *
 * It has three slots, each a stack: the 3D view, the right column and the portraits' panel on the band under the view.
 * A screen over it puts pages into them, see `GameScreenOverlay`. What such a page covers takes no input when the page
 * is modal, and isn't drawn when it's opaque.
 *
 * In an interface bigger than vanilla's, the frame grows around the 3D view: the top and left strips repeat, the
 * minimap grows by courses of stones, flagstones take what is left of the right column, and the portraits stay centered
 * on a band of slab with bays. The pieces of the vanilla frame are panels with their controls where the art has them.
 */
class GameScreen : public GUIWindow, public PopupHost {
 public:
    GameScreen();
    virtual ~GameScreen() override;

    /**
     * @param shown                     Whether a game runs. The screen takes no keys before one is loaded.
     */
    void setShown(bool shown);

    virtual void updateWidgets() override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;
    virtual void paint(Renderer *renderer) override;

    /**
     * Opens the Esc menu.
     */
    virtual void escape() override;

    /**
     * Takes the art and the colors of the current skin, see `SetUserInterface()`. The windows over the screen take
     * theirs when they open.
     */
    void applySkin();

    /**
     * @return                          Whether any part of the world shows in the 3D view, so that it has to be drawn.
     */
    [[nodiscard]] bool isWorldShown() const;

    /**
     * @return                          The windows over the screen, topmost first.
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
     * @return                          Height of the minimap's panel at the top of the default column, in art pixels.
     *                                  When the interface changes its size, it changes before
     *                                  `GameScreenOverlay::prepareLayout()` is called.
     */
    [[nodiscard]] int minimapHeight() const {
        return _minimapHeight;
    }

    /**
     * Opens a book of the bookshelf in place of the screen shown, if any, or closes it when it's open.
     *
     * @param book                      Type of the book's window.
     */
    void toggleBook(WindowType book);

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
     * @param point                     Point in window pixels.
     * @return                          Character whose 118 pixel wide slice of the band is at the point, sliced like
     *                                  vanilla's, or nothing.
     */
    [[nodiscard]] std::optional<int> characterAt(Pointi point) const;

    /**
     * @param point                     Point in window pixels.
     * @return                          Whether the point is in vanilla's area of the buff popup, around the party buff
     *                                  icons.
     */
    [[nodiscard]] bool isOverBuffIcons(Pointi point) const;

    /**
     * @param point                     Point in window pixels.
     * @return                          0 or 1 for the hireling portrait at the point, or nothing.
     */
    [[nodiscard]] std::optional<int> hirelingAt(Pointi point) const;

    /**
     * @param point                     Point in window pixels.
     * @return                          Hint of the minimap for the point, or nothing when it isn't on the minimap.
     */
    [[nodiscard]] std::optional<std::string> minimapHintAt(Pointi point) const;

    /**
     * @param point                     Point in window pixels.
     * @return                          The point of the vanilla 640x480 layout that shows the same part of a panel,
     *                                  for code that hit-tests against literal coordinates. A point outside every
     *                                  panel is `(-1, -1)`.
     */
    [[nodiscard]] Pointi legacyPoint(Pointi point) const;

    /**
     * @param anchor                    Part of the screen that the popup keeps vanilla's distance from.
     * @return                          How far popups move from where vanilla draws them, in art pixels. Vanilla places
     *                                  them against its 3D view, so they follow the screen in the middle of the view,
     *                                  or the 3D view itself when no screen is there: centered the same way, and as far
     *                                  below its top. A popup about the portraits, the panel under the minimap or the
     *                                  minimap moves with that part instead.
     */
    [[nodiscard]] virtual Pointi popupOffset(PopupAnchor anchor) const override;

    [[nodiscard]] Button *restButton() {
        return &_rest;
    }

 private:
    /**
     * Part of the screen that vanilla code draws or hit-tests in vanilla coordinates.
     */
    struct LegacyRegion {
        Recti legacyRect;
        ArtScale art; // Where that part is now.
    };

    [[nodiscard]] std::vector<LegacyRegion> legacyRegions() const;

    [[nodiscard]] RgbaImage composeBand(Sizei size) const;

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
     * Fits the grids and the windows' panels to the size of the interface, see `Gui::aboutToLayOut()`.
     *
     * @param size                      Size of the interface in art pixels.
     */
    void prepareLayout(Sizei size);

 private:
    int _bandOffset = 0; // From the left end of the band to the portraits' panel, in art pixels.
    int _minimapHeight = 0;
    GraphicsImage *_rightPanel = nullptr; // Image the right column was composed from.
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
    HudPanel _minimap; // The map, the compass, the frame, torchlight and wizard eye. Grows with the courses.
    MinimapView _minimapView;
    MinimapCompass _compass;
    ComposedPicture _minimapFrame; // Reaches into the info panel.
    HintArea _dateTime;
    MinimapIcons _minimapIcons;

    HudPanel _info; // Party buff icons, zoom buttons, hirelings. The compass is the minimap's, under its frame.
    PartyBuffIcons _buffIcons;
    CanvasPanel _zoomRow; // The zoom buttons, where the wheel zooms the minimap.
    Button _zoomIn;
    Button _zoomOut;
    HirelingsRow _hirelings;

    HudPanel _lower; // Food and gold, the bookshelf, the four buttons.
    FoodAndGoldCounters _counters;
    HintArea _foodHint;
    HintArea _goldHint;
    struct Tome {
        Button button; // Shows the tome pulled out while it flashes.
        Picture pulledOut; // The tome pulled out while its book is open, over the other tomes.
        const bool *flashes = nullptr; // Whether the tome flashes, or null for one that never does.
        WindowType book = WINDOW_NULL;
    };
    std::array<Tome, 5> _tomes;
    Button _castSpell;
    Button _rest;
    Button _quickReference;
    Button _gameSettings;

    GridPanel _bandGrid; // Keeps the portraits centered on the band.
    ComposedPicture _band;
    StackPanel _bandSlot;
    HudPanel _bandPanel; // Status bar text and the four characters.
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
 * Screen over the game screen. It puts `page()` into the view slot, with its panel in the middle of the 3D view, and a
 * page into the column slot, see `GameScreen`. Both are modal, so that the world, the buttons of the default column and
 * their keys don't act under the screen. The portraits and their keys do.
 */
class GameScreenOverlay : public GUIWindow {
 public:
    /**
     * @param type                      Type of the window.
     */
    explicit GameScreenOverlay(WindowType type);
    virtual ~GameScreenOverlay() override;

    virtual void close() override;

    /**
     * Fits the screen to the game screen's layout. The game screen calls it before every layout.
     *
     * @param viewSize                  Size that the 3D view will have, in art pixels.
     * @param columnHeight              Height of the right column above its bottom panel, in art pixels.
     */
    virtual void prepareLayout(Sizei viewSize, int columnHeight);

    /**
     * @return                          What `page()` shows over the 3D view.
     */
    [[nodiscard]] ViewPanel *viewPanel() {
        return &_viewPanel;
    }

    [[nodiscard]] const ViewPanel *viewPanel() const {
        return &_viewPanel;
    }

    /**
     * @return                          The screen's own right column when that's the one shown, or null.
     */
    [[nodiscard]] const ScreenColumn *shownColumn() const {
        return _column.isPlaced() ? &_column : nullptr;
    }

 protected:
    /**
     * Sizes the panel of `view()` for the 3D view it goes in.
     *
     * @param viewSize                  Size of the 3D view in art pixels.
     */
    virtual void fitView(Sizei viewSize) {}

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

/**
 * What is around the 3D view in the interface, in art pixels: the strips, the right column and the band.
 */
inline constexpr Marginsi VIEW_MARGINS = {8, 8, 172, 128};

/**
 * @param size                          Size of the interface in art pixels.
 * @return                              Size of the 3D view in it.
 */
[[nodiscard]] Sizei viewSizeIn(Sizei size);

/**
 * @return                              The game screen, or null before it exists.
 */
[[nodiscard]] GameScreen *gameScreen();

/**
 * @param point                         Mouse position in window pixels.
 * @return                              The point of the vanilla game screen it is over when the game screen is shown,
 *                                      see `GameScreen::legacyPoint()`, or `point` in art pixels otherwise.
 */
[[nodiscard]] Pointi GameUI_LegacyPoint(Pointi point);
