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

class GameScreenOverlay;
class GraphicsImage;

/**
 * Where a window over the game screen puts a panel.
 */
enum class GameScreenPlace {
    GAME_SCREEN_VIEW, // In the middle of the 3D view at the panel's size. A larger view shows the world or a backdrop around it.
    GAME_SCREEN_LOWER, // Over the panel with food, gold, the bookshelf and the four buttons.
    GAME_SCREEN_COLUMN_TOP, // At the top of the right column, which then shows the paperdoll's frame instead of the minimap and the panels.
    GAME_SCREEN_COLUMN_BOTTOM, // At the bottom of that column, where food and gold are.
    GAME_SCREEN_VIEW_AREA, // Over the 3D view and the strips of the frame above and left of it.
    GAME_SCREEN_COLUMN_WINDOW, // Over the top of the right column like the top part, but under the column's frame.
    GAME_SCREEN_WORLD, // Over the 3D view, filling it.
    GAME_SCREEN_BAND, // Over the band with the status bar and the characters' portraits.
    GAME_SCREEN_INFO, // Over the panel of the right column with the hirelings.
    GAME_SCREEN_WHOLE_SCREEN, // Over the whole screen.
};
using enum GameScreenPlace;

/**
 * Game screen. In an interface bigger than vanilla's, the frame grows around the 3D view: the top and left strips
 * repeat, the minimap grows by courses of stones, flagstones take what is left of the right column, and the portraits
 * stay centered on a band of slab with bays. The pieces of the vanilla frame are panels with their controls where the
 * art has them.
 */
class GameScreenGui : public Gui, public PopupHost {
 public:
    explicit GameScreenGui(GUIWindow *primaryWindow);
    virtual ~GameScreenGui() override;

    void draw();

    /**
     * @return                          Whether the world shows around a window's panel that covers the 3D view, which
     *                                  happens when the 3D view is larger than it and no window hides the world.
     */
    [[nodiscard]] bool showsWorldAroundView() const;

    /**
     * Puts a panel of a window over the game screen on it. The window paints the panel, and the panel takes the
     * mouse before the game screen's own controls.
     *
     * @param window                    Window the panel belongs to.
     * @param panel                     Panel to put on the screen. A panel that goes over a panel of the game screen
     *                                  gets that panel's size.
     * @param place                     Where it goes.
     */
    void addPart(GameScreenOverlay *window, Panel *panel, GameScreenPlace place);

    /**
     * Takes the panels of a window off the screen.
     *
     * @param window                    Window that added them with `addPart()`.
     */
    void removeParts(GameScreenOverlay *window);

    /**
     * Paints the frame of the right column over what a window drew in its column places, for a window that shows
     * through the frame like the paperdoll.
     */
    void paintColumnFrame();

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

    [[nodiscard]] Button &restButton() {
        return _rest;
    }

    [[nodiscard]] Button &quickReferenceButton() {
        return _quickReference;
    }

    [[nodiscard]] Button &gameSettingsButton() {
        return _gameSettings;
    }

    [[nodiscard]] Button &npcLeftButton() {
        return _npcLeft;
    }

    virtual void unplace() override;

 protected:
    /**
     * @return                          Focus of the screen's active window, see `activeWindow()`, the screen's own for
     *                                  the primary window.
     */
    [[nodiscard]] virtual const FocusScope *activeFocusScope() const override;

    virtual void prepareLayout(Sizei size) override;
    virtual void finishLayout() override;

 private:
    struct Part {
        GameScreenOverlay *window = nullptr;
        Panel *panel = nullptr;
        GameScreenPlace place = GAME_SCREEN_VIEW;
    };

    /**
     * Part of the screen that vanilla code draws or hit-tests in vanilla coordinates.
     */
    struct LegacyRegion {
        Recti legacyRect;
        Recti rect; // Where that part is now, with the same size.
    };

    [[nodiscard]] std::vector<LegacyRegion> legacyRegions() const;

    /**
     * @return                          The topmost window that has widgets on the screen, or null.
     */
    [[nodiscard]] GameScreenOverlay *topOverlay() const;

    [[nodiscard]] bool coversView() const;

    /**
     * @return                          Whether the 3D view is larger than vanilla's, so that it shows around a window's
     *                                  panels.
     */
    [[nodiscard]] bool viewIsLarger() const;
    [[nodiscard]] bool coversColumn() const;
    [[nodiscard]] bool hidesWorld() const;

    /**
     * @return                          Picture to show in the 3D view around the windows' panels, from the topmost
     *                                  window that has one, or null.
     */
    [[nodiscard]] GraphicsImage *viewBackdrop() const;

    /**
     * @param place                     A place of the right column.
     * @return                          The panel a window has there, or null.
     */
    [[nodiscard]] const Panel *partAt(GameScreenPlace place) const;

    [[nodiscard]] RgbaImage composeBand(Sizei size) const;
    [[nodiscard]] RgbaImage composeRightColumn(Sizei size) const;

    void zoomIn();
    void zoomOut();
    void scrollHirelingsLeft();
    void scrollHirelingsRight();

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
     * Closes the screen shown and defers the Escape of the primary window, which opens the game menu. While the window
     * that waits for a spell's target is open, the Escape cancels the spell instead.
     */
    void openGameMenu();

 private:
    GUIWindow *_primaryWindow = nullptr;
    int _courses = 0; // Extra courses of stones in the minimap frame, 55 units each.
    bool _columnCovered = false;
    bool _columnTablet = false; // The frame's window in the covered column reaches down to its bottom panel.
    GraphicsImage *_skin = nullptr; // Right panel image the frame art was composed from.
    Time _bookFlashTime; // When the flashing tomes last turned on or off.
    bool _bookFlashOn = false;
    std::vector<Part> _parts;

    GridLayout _bandGrid;
    GridLayout _rightGrid;
    GridLayout _viewGrid; // Centers windows' panels in the 3D view.
    GridLayout _viewFrameGrid; // Centers the border around windows' panels in the 3D view.
    ComposedPicture _topStrip;
    ComposedPicture _leftStrip;
    ComposedPicture _band;
    ComposedPicture _rightColumn;
    ViewFrame _viewFrame; // Around a window's panel in the 3D view, only its sides when the view is too low for it.
    GameViewport _viewport;
    ViewportIcons _viewportIcons;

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

    HudPanel _bandPanel; // Status bar text and the four characters.
    Label _status;
    std::array<CharacterSlot, 4> _characters = {CharacterSlot(0), CharacterSlot(1), CharacterSlot(2), CharacterSlot(3)};
};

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
    HIRELINGS_SCROLLABLE, // Only the arrows that scroll the portraits, for a window that targets the hirelings.
};
using enum HirelingInput;

/**
 * Window over the game screen whose widgets are in the game screen's tree, on panels that it owns. It paints them when
 * it's updated, in its place among the windows. While it's the topmost such window, neither the game screen's own
 * controls nor the panels of the windows under it take the mouse, like under vanilla's windows, which cover the whole
 * screen. A window can belong to the one under it, which then keeps taking the mouse.
 *
 * The window's `frameRect` is the vanilla 640x480 screen placed so that the view panel is where vanilla has the 3D
 * view. Vanilla's hover code takes a frame 480 units tall for one that covers the windows behind it.
 */
class GameScreenOverlay : public GUIWindow {
 public:
    /**
     * @param type                      Type of the window.
     * @param characters                Whether the characters on the band take the mouse while the window is open.
     * @param hirelings                 Which controls of the panel with the hirelings take the mouse while the window
     *                                  is open.
     */
    GameScreenOverlay(WindowType type, CharacterInput characters, HirelingInput hirelings = HIRELINGS_INACTIVE);
    virtual ~GameScreenOverlay() override;

    virtual Gui *gui() override;

    /**
     * Paints the window's panels. A derived window brings their widgets up to date before.
     */
    virtual void Update() override;

    [[nodiscard]] CharacterInput characterInput() const {
        return _characters;
    }

    [[nodiscard]] HirelingInput hirelingInput() const {
        return _hirelings;
    }

    /**
     * @return                          Focus of the window's widgets, which they keep while windows over this one are
     *                                  open.
     */
    [[nodiscard]] FocusScope &focusScope() {
        return _focusScope;
    }

    /**
     * @return                          Whether the window has panels on the screen.
     */
    [[nodiscard]] bool hasParts() const {
        return !_parts.empty();
    }

    /**
     * @return                          Whether the window is a part of the window under it, like a conversation in a
     *                                  house, so that the window under it keeps taking the mouse.
     */
    [[nodiscard]] virtual bool belongsToWindowBelow() const {
        return false;
    }

    /**
     * Sizes the panel of `view()` for the 3D view it goes in. The game screen calls it before every layout.
     *
     * @param viewSize                  Size of the 3D view in units.
     */
    virtual void fitView(Sizei viewSize) {}

    /**
     * @return                          Whether the status bar shows its text while the window is on top.
     */
    [[nodiscard]] bool showsStatusText() const {
        return _showsStatusText;
    }

    /**
     * @return                          Whether the window shows the dialogue tablet in the right column, see
     *                                  `showColumnTablet()`.
     */
    [[nodiscard]] bool hasColumnTablet() const {
        return _tablet.parent() != nullptr;
    }

    /**
     * @return                          Border around the panel in the middle of the 3D view, see `setViewFrameStyle()`.
     */
    [[nodiscard]] ViewFrameStyle viewFrameStyle() const {
        return _viewFrameStyle;
    }

    /**
     * @return                          Whether the 3D view hides the world around the window's panels, see
     *                                  `setHidesWorld()`.
     */
    [[nodiscard]] bool hidesWorld() const {
        return _hidesWorld;
    }

    /**
     * @return                          Picture that fills the 3D view around the window's panels when the window hides
     *                                  the world and the view is larger than vanilla's, or null for black there.
     */
    [[nodiscard]] virtual GraphicsImage *viewBackdrop() {
        return nullptr;
    }

    /**
     * Sizes the window's panels at the top of the right column, and its tablet, for the game screen's layout, and
     * centers `columnBody()` in the column.
     *
     * @param height                    Height of the column above its bottom panel.
     */
    void setColumnHeight(int height);

 protected:
    /**
     * @return                          The window's panels on the game screen, in the order they went on it, or the
     *                                  widgets of its own tree for a window that has one.
     */
    [[nodiscard]] virtual std::vector<Widget *> topLevelWidgets() override;

    /**
     * @return                          Panel of the window in the middle of the 3D view, which goes on the screen
     *                                  with the first call. The window gives it a background or a size, and children.
     *                                  It takes every click on it.
     */
    CanvasPanel &view();

    /**
     * @param style                     Border around the panel of `view()`, for art that vanilla framed with the 3D
     *                                  view's edges. It shows when the 3D view is wide enough for it, and only its
     *                                  sides when the view is too low for the rest.
     */
    void setViewFrameStyle(ViewFrameStyle style) {
        _viewFrameStyle = style;
    }

    /**
     * @param hides                     Whether the 3D view hides the world around the window's panels. When the view
     *                                  is larger than vanilla's, a window that hides the world shows its
     *                                  `viewBackdrop()` there, or black when it has none, and a window that doesn't
     *                                  shows the world. The backdrop and the world are dimmed, and blurred with
     *                                  `Renderer::blurRect()`.
     */
    void setHidesWorld(bool hides) {
        _hidesWorld = hides;
    }

    /**
     * @return                          Panel over the one with food, gold, the bookshelf and the four buttons, at
     *                                  its size and with points of its art, which vanilla has at (468, 314). It goes
     *                                  on the screen with the first call, and only its children take the mouse.
     */
    CanvasPanel &lower();

    /**
     * @return                          Panel over the band with the status bar and the characters' portraits, at its
     *                                  size and with points of its art, which vanilla has at (0, 352). It goes on the
     *                                  screen with the first call, and only its children take the mouse.
     */
    CanvasPanel &band();

    /**
     * @return                          Panel over the panel of the right column with the zoom buttons and the
     *                                  hirelings, at its size and with points of its art, which vanilla has at (468,
     *                                  130). It goes on the screen with the first call, and only its children take
     *                                  the mouse.
     */
    CanvasPanel &info();

    /**
     * @return                          Panel at the top of the right column, 172 units wide and reaching down to the
     *                                  column's bottom panel. Vanilla has its top 352 units at (468, 0). It goes on the
     *                                  screen with the first call, and only its children take the mouse.
     */
    CanvasPanel &columnTop();

    /**
     * @return                          Panel of vanilla's 352 units of the column in `columnTop()`, moved down to stay
     *                                  centered in a taller column. What vanilla put under the column's header goes
     *                                  there, at vanilla's positions. Only its children take the mouse.
     */
    CanvasPanel &columnBody();

    /**
     * @return                          Panel at the bottom of the right column, 172 by 128 units, with the food and
     *                                  gold counters. It goes on the screen with the first call, and only its children
     *                                  take the mouse.
     */
    CanvasPanel &columnBottom();

    /**
     * @return                          Panel over the 3D view and the strips of the frame above and left of it, with
     *                                  a grid of one cell that fills it. It goes on the screen with the first call,
     *                                  which has to come before the call to `view()`, so that the view panel is over
     *                                  it. Only its children take the mouse.
     */
    GridPanel &viewArea();

    /**
     * @return                          Panel over the 3D view, filling it, with a grid of one cell that fills it. It
     *                                  goes on the screen with the first call, and only its children take the mouse.
     */
    GridPanel &world();

    /**
     * @return                          Panel over the whole screen, with a grid of one cell that fills it. It goes on
     *                                  the screen with the first call, over the panels that the window put there
     *                                  before, and only its children take the mouse.
     */
    GridPanel &wholeScreen();

    void setShowsStatusText(bool shows) {
        _showsStatusText = shows;
    }

    /**
     * @return                          Panel at the top of the right column like `columnTop()`, which is painted
     *                                  under the column's frame, so that it shows through the frame's window. It goes
     *                                  on the screen with the first call, and only its children take the mouse.
     */
    CanvasPanel &columnWindow();

    /**
     * Shows the dark tablet of dialogues in the frame's window of the right column. The window and the tablet reach
     * down to the column's bottom panel.
     */
    void showColumnTablet();

 private:
    void addPart(Panel *panel, GameScreenPlace place);

 private:
    CharacterInput _characters = CHARACTERS_INACTIVE;
    HirelingInput _hirelings = HIRELINGS_INACTIVE;
    bool _showsStatusText = true;
    ViewFrameStyle _viewFrameStyle = VIEW_FRAME_NONE;
    bool _hidesWorld = false;
    CanvasPanel _view;
    CanvasPanel _lower;
    CanvasPanel _band;
    CanvasPanel _info;
    CanvasPanel _columnTop;
    CanvasPanel _columnBody;
    CanvasPanel _columnBottom;
    CanvasPanel _columnWindow;
    GridPanel _viewArea;
    GridPanel _world;
    GridPanel _wholeScreen;
    ComposedPicture _tablet;
    FoodAndGoldCounters _counters;
    std::vector<Panel *> _parts; // The panels on the screen, in the order they are painted.
    FocusScope _focusScope;
};

/**
 * The primary window, whose widget tree is the game screen. It's shown while a game runs, see `Game::gameLoop()`, so
 * that the game screen takes no keys before a game is loaded. Its shortcuts save the game and load the quick save.
 */
class GUIWindow_GameUi : public GUIWindow {
 public:
    GUIWindow_GameUi();
    virtual ~GUIWindow_GameUi() override;

    virtual Gui *gui() override;

    /**
     * Opens the Esc menu, or cancels the spell that waits for its target.
     *
     * @return                          True.
     */
    virtual bool escape() override;

    [[nodiscard]] GameScreenGui *gameScreen() {
        return _gui.get();
    }

    /**
     * Creates the widget tree, once the art it's made of is loaded.
     */
    void createGui();

 private:
    std::unique_ptr<GameScreenGui> _gui;
    Shortcut _quickSave;
    Shortcut _quickLoad; // Also under the Esc menu and its pages.
};

/**
 * @return                              The game screen's widget tree, or null before the game screen exists.
 */
[[nodiscard]] GameScreenGui *gameScreen();

/**
 * @param point                         Mouse position in interface units.
 * @return                              The point of the vanilla game screen it is over when the game screen is shown,
 *                                      see `GameScreenGui::legacyPoint()`, or `point` otherwise.
 */
[[nodiscard]] Pointi GameUI_LegacyPoint(Pointi point);
