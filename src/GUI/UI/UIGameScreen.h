#pragma once

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ComposedPicture.h"
#include "GUI/UI/PopupBox.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Panel.h"

class GameScreenOverlay;
class GraphicsImage;

/**
 * Where a window over the game screen puts a panel.
 */
enum class GameScreenPlace {
    GAME_SCREEN_VIEW, // In the middle of the 3D view at the panel's size, over the blurred and dimmed world.
    GAME_SCREEN_LOWER, // Over the panel with food, gold, the bookshelf and the four buttons.
    GAME_SCREEN_COLUMN_TOP, // At the top of the right column, which then shows the paperdoll's frame instead of the minimap and the panels.
    GAME_SCREEN_COLUMN_BOTTOM, // At the bottom of that column, where food and gold are.
    GAME_SCREEN_VIEW_AREA, // Over the 3D view and the strips of the frame above and left of it.
    GAME_SCREEN_COLUMN_WINDOW, // Over the top of the right column like the top part, but under the column's frame.
    GAME_SCREEN_WORLD, // Over the 3D view, filling it.
    GAME_SCREEN_BAND, // Over the band with the status bar and the characters' portraits.
    GAME_SCREEN_INFO, // Over the panel of the right column with the hirelings.
};
using enum GameScreenPlace;

/**
 * Border around a window's panel in the middle of the 3D view, see `GameScreenOverlay::setViewFrame()`.
 */
enum class ViewFrameStyle {
    VIEW_FRAME_NONE,
    VIEW_FRAME_STONE, // The stone border of popups, 7 units thick.
    VIEW_FRAME_CHAIN, // The gold chain around Town Portal's map, 10 units thick.
};
using enum ViewFrameStyle;

/**
 * @param style                         Border around the panel.
 * @param panelSize                     Size of a window's panel in the middle of the 3D view.
 * @param viewSize                      Size of the 3D view.
 * @return                              Whether the 3D view is wide enough for the border around the panel, false for
 *                                      no border. A view too low for it gets the border's sides, see
 *                                      `GameScreenOverlay::setViewFrame()`.
 */
[[nodiscard]] bool viewFrameFits(ViewFrameStyle style, Sizei panelSize, Sizei viewSize);

/**
 * Panel of the game screen made from a piece of the vanilla frame, with its controls where the art has them. It knows
 * its place in the vanilla 640x480 layout, for code that hit-tests against vanilla coordinates.
 */
class HudPanel : public CanvasPanel {
 public:
    /**
     * @param legacyRect                Where the panel is in the vanilla layout. The panel starts at its size.
     */
    explicit HudPanel(const Recti &legacyRect);

    [[nodiscard]] const Recti &legacyRect() const {
        return _legacyRect;
    }

    /**
     * @return                          How far the panel is from its vanilla place.
     */
    [[nodiscard]] Pointi offset() const;

 private:
    Recti _legacyRect;
};

/**
 * Widget that only shows a status bar text while the mouse is over it.
 */
class HintArea : public Widget {
 public:
    /**
     * @param size                      Size of the area. Vanilla areas were closed intervals, a unit larger than their
     *                                  stated size.
     * @param hintFunction              Makes the text.
     */
    HintArea(Sizei size, std::function<std::string()> hintFunction);

    void setSize(Sizei size);
};

/**
 * Button whose hit area is the oval inscribed in its rectangle, the shape of a character's portrait.
 */
class OvalButton : public Button {
 public:
    [[nodiscard]] virtual Widget *widgetAt(Pointi point) override;
};

/**
 * A character's place on the band: the portrait with its alert and selection frame, the health and mana bars and the
 * buff icons.
 */
class CharacterSlot : public CanvasPanel {
 public:
    explicit CharacterSlot(int index);

    [[nodiscard]] Button &portrait() {
        return _portrait;
    }

 protected:
    virtual void paintBackground() override;

 private:
    int _index = 0;
    OvalButton _portrait;
    HintArea _health;
    HintArea _mana;
};

/**
 * One of the two hireling portraits of the right column.
 */
class HirelingButton : public Button {
 public:
    explicit HirelingButton(int slot);

    virtual void paint() override;

 private:
    int _slot = 0;
};

/**
 * The 3D view of the game screen. `pViewport` follows its rectangle, and clicks on it go to the game.
 */
class GameViewport : public Button {
 public:
    GameViewport();

    [[nodiscard]] virtual Recti hitRect() const override;
    virtual void placed() override;
    virtual void unplaced() override;
};

/**
 * Icons in the corners of the 3D view: Fly at the top left, Water Walk at the top right and the turn-based mode hand
 * at the bottom right.
 */
class ViewportIcons : public Widget {
 public:
    ViewportIcons();

    virtual void paint() override;
};

/**
 * The map of the minimap, with the party's arrow and the dots of what's around it.
 */
class MinimapView : public Widget {
 public:
    MinimapView();

    /**
     * @param point                     Point in units from the widget's top left corner. Points past the map's edges
     *                                  are on the map's scale too.
     * @return                          Hint for that point of the map.
     */
    [[nodiscard]] std::string hintAt(Pointi point) const;

    virtual void paint() override;
};

/**
 * The compass strip in its opening under the minimap's frame. It slides as the party turns.
 */
class MinimapCompass : public Widget {
 public:
    MinimapCompass();

    virtual void paint() override;
};

/**
 * Torchlight and Wizard Eye icons in the top corners of the minimap's frame, at the widget's top corners.
 */
class MinimapIcons : public Widget {
 public:
    MinimapIcons();

    virtual void paint() override;
};

/**
 * The party's buff icons over the info panel, which the widget covers.
 */
class PartyBuffIcons : public Widget {
 public:
    PartyBuffIcons();

    virtual void paint() override;
};

/**
 * The party's food and gold, right-aligned in the boxes of the right column's art, with the column's left edge at the
 * panel's.
 */
class FoodAndGoldCounters : public CanvasPanel {
 public:
    FoodAndGoldCounters();
    virtual ~FoodAndGoldCounters() override;

    void setFont(GUIFont *font);

    virtual void paint() override;

 private:
    Label _food;
    Label _gold;
};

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
     * @return                          0 or 1 for the hireling portrait whose area of the popup is at the point, or
     *                                  nothing.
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
     *                                  for code that hit-tests against literal coordinates. A point over the tall
     *                                  minimap lands on the vanilla map, a point outside every panel is `(-1, -1)`.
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

    /**
     * @return                          The buttons of the game screen, for the primary window to register.
     */
    [[nodiscard]] std::vector<Button *> buttons();

    [[nodiscard]] Button &castSpellButton() {
        return _castSpell;
    }

    [[nodiscard]] Button &restButton() {
        return _rest;
    }

    [[nodiscard]] Button &quickReferenceButton() {
        return _quickReference;
    }

    [[nodiscard]] Button &gameSettingsButton() {
        return _gameSettings;
    }

    [[nodiscard]] Button &zoomInButton() {
        return _zoomIn;
    }

    [[nodiscard]] Button &zoomOutButton() {
        return _zoomOut;
    }

    [[nodiscard]] Button &npcLeftButton() {
        return _npcLeft;
    }

    [[nodiscard]] Button &npcRightButton() {
        return _npcRight;
    }

    virtual void unplace() override;

 protected:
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
     * @param place                     A place of the right column.
     * @return                          The panel a window has there, or null.
     */
    [[nodiscard]] const Panel *partAt(GameScreenPlace place) const;

    [[nodiscard]] RgbaImage composeBand(Sizei size) const;
    [[nodiscard]] RgbaImage composeRightColumn(Sizei size) const;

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
    PopupBorder _stoneFrame; // Around a window's panel in the 3D view, only its sides when the view is too low for it.
    ComposedPicture _chainFrame; // The same for a window with Town Portal's chain.
    PopupBorderEdges _chainEdges = POPUP_BORDER_ALL;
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
    Button _zoomIn;
    Button _zoomOut;
    std::array<HirelingButton, 2> _hirelings = {HirelingButton(0), HirelingButton(1)};
    Button _npcLeft;
    Button _npcRight;

    HudPanel _lower; // Food and gold, the bookshelf, the four buttons.
    FoodAndGoldCounters _counters;
    HintArea _foodHint;
    HintArea _goldHint;
    std::array<Button, 5> _tomes;
    std::array<const bool *, 5> _tomeFlashes = {}; // Whether each tome's book has news, or null.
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
     */
    GameScreenOverlay(WindowType type, CharacterInput characters);
    virtual ~GameScreenOverlay() override;

    virtual Gui *gui() override;

    /**
     * Paints the window's panels. A derived window brings their widgets up to date before.
     */
    virtual void Update() override;

    [[nodiscard]] CharacterInput characterInput() const {
        return _characters;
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
     * Fits what the window put in the right column to the column's height. `setColumnHeight()` calls it.
     *
     * @param height                    Height of the column above its bottom panel, 352 units in vanilla.
     */
    virtual void fitColumn(int height) {}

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
     * @return                          Border around the panel in the middle of the 3D view, see `setViewFrame()`.
     */
    [[nodiscard]] ViewFrameStyle viewFrame() const {
        return _viewFrame;
    }

    /**
     * @return                          Whether the 3D view hides the world around the window's panels, see
     *                                  `setHidesWorld()`.
     */
    [[nodiscard]] bool hidesWorld() const {
        return _hidesWorld;
    }

    /**
     * Sizes the window's panels at the top of the right column, and its tablet, for the game screen's layout.
     *
     * @param height                    Height of the column above its bottom panel.
     */
    void setColumnHeight(int height);

    /**
     * @return                          How far down what vanilla put in the 352 units of the column goes to stay
     *                                  centered in a taller column.
     */
    [[nodiscard]] int columnBodyShift() const {
        return std::max(0, (_columnHeight - 352) / 2);
    }

 protected:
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
    void setViewFrame(ViewFrameStyle style) {
        _viewFrame = style;
    }

    /**
     * @param hides                     Whether the 3D view hides the world around the window's panels, for a window
     *                                  inside a building. It shows a still of the house movie there, blurred and
     *                                  dimmed, or black when no movie plays. Otherwise the world shows there, blurred
     *                                  and dimmed too.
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
    bool _showsStatusText = true;
    int _columnHeight = 352;
    ViewFrameStyle _viewFrame = VIEW_FRAME_NONE;
    bool _hidesWorld = false;
    CanvasPanel _view;
    CanvasPanel _lower;
    CanvasPanel _band;
    CanvasPanel _info;
    CanvasPanel _columnTop;
    CanvasPanel _columnBottom;
    CanvasPanel _columnWindow;
    GridPanel _viewArea;
    GridPanel _world;
    ComposedPicture _tablet;
    FoodAndGoldCounters _counters;
    std::vector<Panel *> _parts; // The panels on the screen, in the order they are painted.
};

/**
 * The primary window, whose widget tree is the game screen.
 */
class GUIWindow_GameUi : public GUIWindow {
 public:
    GUIWindow_GameUi();
    virtual ~GUIWindow_GameUi() override;

    virtual Gui *gui() override;

    [[nodiscard]] GameScreenGui *gameScreen() {
        return _gui.get();
    }

    /**
     * Creates the widget tree, once the art it's made of is loaded.
     */
    void createGui();

 private:
    std::unique_ptr<GameScreenGui> _gui;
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


