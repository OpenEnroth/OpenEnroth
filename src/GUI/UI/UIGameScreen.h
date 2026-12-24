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
#include "GUI/UI/GameScreen/HirelingButton.h"
#include "GUI/UI/GameScreen/HudPanel.h"
#include "GUI/UI/GameScreen/MinimapCompass.h"
#include "GUI/UI/GameScreen/MinimapIcons.h"
#include "GUI/UI/GameScreen/MinimapView.h"
#include "GUI/UI/GameScreen/PartyBuffIcons.h"
#include "GUI/UI/GameScreen/ViewFrame.h"
#include "GUI/UI/GameScreen/ViewportIcons.h"
#include "GUI/UI/GameScreen/WorldHotkeys.h"
#include "GUI/UI/PopupBox.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ComposedPicture.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/HintArea.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/MouseBlock.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/StackPanel.h"
#include "GUI/Widgets/SwitchPanel.h"
#include "GUI/Widgets/WheelNotches.h"

class GameScreenOverlay;
class GraphicsImage;

/**
 * Whether the portraits and the bars of the characters take the mouse while a window over the game screen is open.
 */
enum class CharacterInput {
    CHARACTERS_INACTIVE,
    CHARACTERS_ACTIVE, // Like under vanilla's windows that make buttons for them.
};
using enum CharacterInput;

/**
 * Which controls of the panel with the hirelings take the mouse while a window over the game screen is open.
 */
enum class HirelingInput {
    HIRELINGS_INACTIVE,
    HIRELINGS_ACTIVE, // The portraits and what scrolls them, for a window that targets the hirelings.
};
using enum HirelingInput;

/**
 * Game screen, the primary window. It's shown while a game runs, see `setShown()`.
 *
 * The windows over it put pages into its slots, see `GameScreenOverlay`: the view slot has the 3D view with a page over
 * it for each window, the column slot shows the default right column or the page of the topmost window that has one, and
 * the lower slot has the bookshelf's panel with the windows' buttons over it.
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
     * @return                          Whether a window that doesn't fill the interface keeps input from the screen,
     *                                  like the Esc menu.
     */
    [[nodiscard]] bool isUnderMenu() const;

    /**
     * @return                          Whether any part of the world shows in the 3D view, so that it has to be drawn.
     */
    [[nodiscard]] bool isWorldShown() const;

    /**
     * @return                          The windows over the screen, topmost first.
     */
    [[nodiscard]] std::vector<GameScreenOverlay *> overlays() const;

    /**
     * @return                          Rectangle of the 3D view in interface units.
     */
    [[nodiscard]] Recti viewRect() const {
        return _viewport.rect();
    }

    /**
     * @return                          The 3D view, its icons, and the pages of the windows over them.
     */
    [[nodiscard]] StackPanel *viewSlot() {
        return &_viewSlot;
    }

    /**
     * @return                          Button on the strips above and to the left of `viewSlot()`, for a window that
     *                                  takes the clicks there. It does nothing by itself.
     */
    [[nodiscard]] Button *viewBorder() {
        return &_viewBorder;
    }

    /**
     * @return                          The right column, the default one or a window's.
     */
    [[nodiscard]] SwitchPanel *columnSlot() {
        return &_columnSlot;
    }

    /**
     * @return                          The panel with food, gold, the bookshelf and the four buttons, and the windows'
     *                                  buttons over it.
     */
    [[nodiscard]] StackPanel *lowerSlot() {
        return &_lowerSlot;
    }

    /**
     * @param characters                Whether the characters on the band take the mouse.
     * @param hirelings                 Which controls of the panel with the hirelings do.
     * @return                          The widgets of the screen that don't take the mouse then, for a window's
     *                                  `MouseBlock`.
     */
    [[nodiscard]] std::vector<Widget *> inactiveWidgets(CharacterInput characters, HirelingInput hirelings);

    /**
     * @param point                     Point in interface units.
     * @return                          Character whose 118-unit slice of the band is at the point, sliced like
     *                                  vanilla's, or nothing.
     */
    [[nodiscard]] std::optional<int> characterAt(Pointi point) const;

    /**
     * @param point                     Point in interface units.
     * @return                          Whether the point is in vanilla's area of the buff popup, around the party buff
     *                                  icons.
     */
    [[nodiscard]] bool isOverBuffIcons(Pointi point) const;

    /**
     * @param point                     Point in interface units.
     * @return                          0 or 1 for the hireling portrait at the point, or nothing.
     */
    [[nodiscard]] std::optional<int> hirelingAt(Pointi point) const;

    /**
     * @param point                     Point in interface units.
     * @return                          Hint of the minimap for the point, or nothing when it isn't on the minimap.
     */
    [[nodiscard]] std::optional<std::string> minimapHintAt(Pointi point) const;

    /**
     * @param point                     Point in interface units.
     * @return                          The point of the vanilla 640x480 layout that shows the same part of a panel,
     *                                  for code that hit-tests against literal coordinates. A point outside every
     *                                  panel is `(-1, -1)`.
     */
    [[nodiscard]] Pointi legacyPoint(Pointi point) const;

    /**
     * @param anchor                    Part of the screen that the popup keeps vanilla's distance from.
     * @return                          How far popups move from where vanilla draws them. Vanilla places them against
     *                                  its 3D view, so they follow the screen in the middle of the view, or the 3D view
     *                                  itself when no screen is there: centered the same way, and as far below its top.
     *                                  A popup about the portraits, the panel under the minimap or the minimap moves
     *                                  with that part instead.
     */
    [[nodiscard]] virtual Pointi popupOffset(PopupAnchor anchor) const override;

    [[nodiscard]] Button *restButton() {
        return &_rest;
    }

    [[nodiscard]] Button *quickReferenceButton() {
        return &_quickReference;
    }

    [[nodiscard]] Button *gameSettingsButton() {
        return &_gameSettings;
    }

    [[nodiscard]] Button *npcLeftButton() {
        return &_npcLeft;
    }

 private:
    /**
     * Part of the screen that vanilla code draws or hit-tests in vanilla coordinates.
     */
    struct LegacyRegion {
        Recti legacyRect;
        Recti rect; // Where that part is now, with the same size.
    };

    [[nodiscard]] std::vector<LegacyRegion> legacyRegions() const;

    [[nodiscard]] RgbaImage composeBand(Sizei size) const;
    [[nodiscard]] RgbaImage composeRightColumn(Sizei size) const;

    void zoomIn();
    void zoomOut();
    void scrollHirelingsLeft();
    void scrollHirelingsRight();

    /**
     * Makes a hireling the target of the spell that waits for one, or starts a conversation with the hireling.
     *
     * @param slot                      0 or 1, counted from the hireling scroll position.
     */
    void hirelingClicked(int slot);

    /**
     * Opens the spellbook with the button shown pressed and a click, or closes it when it's open. Does nothing while
     * the party moves in turn-based mode, without an active character, while the active character recovers, and in a
     * conversation, a house or a question to enter, leave or travel. Underwater it says that it can't, with an error
     * sound.
     */
    void toggleSpellbook();

    /**
     * Opens the rest screen from the game screen, or says why the party can't rest.
     */
    void openRest();

    /**
     * Opens the quick reference with the button shown pressed and a click, or closes it when it's open. Does nothing in
     * a conversation, a house or a question to enter, leave or travel.
     */
    void toggleQuickReference();

    /**
     * Closes the screen shown and defers `escape()`, which opens the game menu.
     */
    void openGameMenu();

    /**
     * Fits the grids and the windows' panels to the size of the interface, see `Gui::aboutToLayOut()`.
     *
     * @param size                      Size of the interface in units.
     */
    void prepareLayout(Sizei size);

 private:
    int _courses = 0; // Extra courses of stones in the minimap frame, 55 units each.
    GraphicsImage *_rightPanel = nullptr; // Image the right column was composed from.
    Time _bookFlashTime; // When the flashing tomes last turned on or off.
    bool _bookFlashOn = false;

    ComposedPicture _topStrip;
    ComposedPicture _leftStrip;
    Button _viewBorder;

    StackPanel _viewSlot;
    GameViewport _viewport;
    ViewportIcons _viewportIcons;

    SwitchPanel _columnSlot;
    GridPanel _column; // The default column, of the panels below.
    ComposedPicture _columnArt;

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
    CanvasPanel _hirelingsRow; // The portraits and their arrows, where the wheel scrolls the hirelings.
    std::array<HirelingButton, 2> _hirelings = {HirelingButton(0), HirelingButton(1)};
    Button _npcLeft;
    Button _npcRight;

    StackPanel _lowerSlot;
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
 * Where the page of a `GameScreenOverlay` goes.
 */
enum class OverlayPlace {
    OVERLAY_ON_VIEW, // In the game screen's view slot, whose pages under it take no input.
    OVERLAY_ON_GAME_SCREEN, // Over the whole game screen, which takes no input, with the content over the 3D view.
    OVERLAY_ALONE, // Over the whole interface, for a window that's shown without the game screen.
};
using enum OverlayPlace;

/**
 * Window over the game screen. Its `page()` covers the 3D view, with the window's panel in the middle, and more of its
 * pages go into the right column and over the bookshelf's panel, see `GameScreen`. A larger 3D view shows the world or a
 * backdrop around the panel, dimmed and blurred.
 *
 * The shortcuts of the game screen's controls act under the window. The mouse is kept from the controls that
 * `CharacterInput` and `HirelingInput` don't leave active, as vanilla's windows cover the whole screen.
 */
class GameScreenOverlay : public GUIWindow {
 public:
    /**
     * @param type                      Type of the window, which goes on the view.
     * @param characters                Whether the characters on the band take the mouse while the window is open.
     * @param hirelings                 Which controls of the panel with the hirelings take the mouse while the window
     *                                  is open.
     */
    GameScreenOverlay(WindowType type, CharacterInput characters, HirelingInput hirelings = HIRELINGS_INACTIVE);

    /**
     * @param type                      Type of the window.
     * @param place                     Where the window's page goes, other than `OVERLAY_ON_VIEW`.
     */
    GameScreenOverlay(WindowType type, OverlayPlace place);
    virtual ~GameScreenOverlay() override;

    /**
     * Paints what the 3D view shows around the panel of `view()`, for a window that has it, unless a window under it
     * did.
     */
    virtual void paint(Renderer *renderer) override;

    [[nodiscard]] OverlayPlace place() const {
        return _place;
    }

    /**
     * Fits the window to the game screen's layout. The game screen calls it before every layout.
     *
     * @param viewRect                  Where the 3D view will be.
     * @param size                      Size of the interface in units.
     */
    void prepareLayout(const Recti &viewRect, Sizei size);

    /**
     * @return                          Whether the status bar shows its text while the window is on top.
     */
    [[nodiscard]] bool showsStatusText() const {
        return _showsStatusText;
    }

    /**
     * @return                          Whether the window has a panel in the middle of the 3D view, see `view()`.
     */
    [[nodiscard]] bool hasView() const {
        return _view.parent();
    }

    /**
     * @return                          Rectangle of the panel of `view()`, which has to be there.
     */
    [[nodiscard]] Recti viewPanelRect() const {
        return _view.rect();
    }

    /**
     * @return                          Whether nothing of the world shows in the 3D view, because the panel fills it
     *                                  or the window hides the world, see `setHidesWorld()`.
     */
    [[nodiscard]] bool coversWorld() const {
        return _coversWorld;
    }

    /**
     * @return                          The window's page of the right column, or null when it isn't the one shown.
     */
    [[nodiscard]] const Widget *shownColumn() const {
        return _column.parent() && _column.isVisible() ? &_column : nullptr;
    }

 protected:
    /**
     * Sizes the panel of `view()` for the 3D view it goes in.
     *
     * @param viewSize                  Size of the 3D view in units.
     */
    virtual void fitView(Sizei viewSize) {}

    /**
     * @return                          Picture that fills the 3D view around the window's panel when the window hides
     *                                  the world and the view is larger than vanilla's, or null for black there.
     */
    [[nodiscard]] virtual GraphicsImage *viewBackdrop() {
        return nullptr;
    }

    /**
     * @return                          Panel of the window in the middle of the 3D view, which goes on the screen
     *                                  with the first call. The window gives it a background or a size, and children.
     */
    CanvasPanel *view();

    /**
     * @param style                     Border around the panel of `view()`, for art that vanilla framed with the 3D
     *                                  view's edges. It shows when the 3D view is wide enough for it, and only its
     *                                  sides when the view is too low for the rest.
     */
    void setViewFrameStyle(ViewFrameStyle style) {
        _viewFrameStyle = style;
    }

    [[nodiscard]] ViewFrameStyle viewFrameStyle() const {
        return _viewFrameStyle;
    }

    /**
     * @param hides                     Whether the 3D view hides the world around the window's panel. When the view
     *                                  is larger than vanilla's, a window that hides the world shows its
     *                                  `viewBackdrop()` there, or black when it has none, and a window that doesn't
     *                                  shows the world. The backdrop and the world are dimmed, and blurred with
     *                                  `Renderer::blurRect()`.
     */
    void setHidesWorld(bool hides) {
        _hidesWorld = hides;
    }

    /**
     * @return                          Panel that fills the 3D view under the panel of `view()`, with a grid of one
     *                                  cell. Only its children take the mouse.
     */
    [[nodiscard]] GridPanel *world() {
        return &_world;
    }

    /**
     * @return                          Panel over the one with food, gold, the bookshelf and the four buttons, at
     *                                  its size and with points of its art, which vanilla has at (468, 314). It goes
     *                                  on the screen with the first call, and only its children take the mouse.
     */
    CanvasPanel *lower();

    /**
     * @return                          Panel at the top of the right column, 172 units wide and reaching down to the
     *                                  column's bottom panel. Vanilla has its top 352 units at (468, 0). With the
     *                                  first call the window's column takes the place of the minimap and the panels
     *                                  under it. Only the panel's children take the mouse, as in the ones below.
     */
    CanvasPanel *columnTop();

    /**
     * @return                          Panel of vanilla's 352 units of the column in `columnTop()`, moved down to stay
     *                                  centered in a taller column. What vanilla put under the column's header goes
     *                                  there, at vanilla's positions.
     */
    CanvasPanel *columnBody();

    /**
     * @return                          Panel at the bottom of the right column, 172 by 128 units, with the food and
     *                                  gold counters.
     */
    CanvasPanel *columnBottom();

    /**
     * @return                          Panel like `columnTop()`, but under the column's frame, so that it shows through
     *                                  the frame's window, like the paperdoll.
     */
    CanvasPanel *columnWindow();

    /**
     * Shows the dark tablet of dialogues in the frame's window of the right column. The window and the tablet reach
     * down to the column's bottom panel.
     */
    void showColumnTablet();

    void setShowsStatusText(bool shows) {
        _showsStatusText = shows;
    }

 private:
    void setUpPage();

    /**
     * Puts the window's page into the column slot, unless it's there.
     */
    void addColumn();

 private:
    OverlayPlace _place = OVERLAY_ON_VIEW;
    std::optional<MouseBlock> _mouseBlock; // On the game screen's controls.
    bool _showsStatusText = true;
    ViewFrameStyle _viewFrameStyle = VIEW_FRAME_NONE;
    bool _hidesWorld = false;
    bool _coversWorld = false; // As of the last layout.
    Recti _viewRect; // As of the last layout.

    StackPanel _viewStack; // What `page()` has over the 3D view.
    ViewFrame _viewFrame; // Around the panel, only its sides when the view is too low for it.
    GridPanel _world;
    CanvasPanel _view;

    CanvasPanel _lower;

    GridPanel _column;
    CanvasPanel _columnWindow;
    ComposedPicture _tablet;
    ComposedPicture _columnFrame;
    MinimapIcons _minimapIcons;
    CanvasPanel _columnTop;
    CanvasPanel _columnBody;
    CanvasPanel _columnBottom;
    FoodAndGoldCounters _counters;
};

/**
 * @return                              The game screen, or null before it exists.
 */
[[nodiscard]] GameScreen *gameScreen();

/**
 * @param point                         Mouse position in interface units.
 * @return                              The point of the vanilla game screen it is over when the game screen is shown,
 *                                      see `GameScreen::legacyPoint()`, or `point` otherwise.
 */
[[nodiscard]] Pointi GameUI_LegacyPoint(Pointi point);
