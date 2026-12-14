#pragma once

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ComposedPicture.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/LegacyBlock.h"
#include "GUI/Widgets/Panel.h"

class GraphicsImage;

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

    /**
     * @param painter                   Draws what's under the panel's children. Gets the panel's top left corner.
     */
    void setPainter(std::function<void(Pointi)> painter) {
        _painter = std::move(painter);
    }

 protected:
    virtual void paintBackground() override;

 private:
    Recti _legacyRect;
    std::function<void(Pointi)> _painter;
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
 * Game screen in the resizable interface. The frame grows around the 3D view: the top and left strips repeat, the
 * minimap grows by courses of stones, a plaque takes what is left of the right column, and the portraits stay
 * centered on a band of slab with bays. The pieces of the vanilla frame are panels with their controls where the art
 * has them.
 */
class GameScreenGui : public Gui {
 public:
    explicit GameScreenGui(GUIWindow *primaryWindow);
    virtual ~GameScreenGui() override;

    void draw();

    /**
     * Draws the food and gold counters over the right panel art that houses, dialogues and the character screen draw
     * over the right column. Vanilla draws them after the windows there, lower than on the game screen.
     */
    void drawFoodAndGold();

    /**
     * @return                          Whether the screen shows the character's stats page instead of the game. The
     *                                  page is drawn at its own size centered over the dimmed world, and the
     *                                  paperdoll takes the right column.
     */
    [[nodiscard]] bool isStatsPage() const {
        return _statsPage;
    }

    /**
     * @return                          Whether the world shows around the stats page, which happens when the 3D view
     *                                  is larger than the page.
     */
    [[nodiscard]] bool showsWorldAroundSheet() const;

    /**
     * Runs vanilla drawing code of the stats page's sheet in its place.
     *
     * @param draw                      Draws the sheet in vanilla coordinates.
     */
    void drawSheet(const LegacyBlock::DrawFunction &draw) const;

    /**
     * Runs vanilla drawing code of the paperdoll in its place.
     *
     * @param draw                      Draws the paperdoll in vanilla coordinates.
     */
    void drawPaperdoll(const LegacyBlock::DrawFunction &draw);

    /**
     * @param point                     Point in interface units.
     * @return                          The point of the vanilla 640x480 layout that shows the same part of a panel,
     *                                  for code that hit-tests against literal coordinates. A point over the tall
     *                                  minimap lands on the vanilla map, a point outside every panel is `(-1, -1)`.
     */
    [[nodiscard]] Pointi legacyPoint(Pointi point) const;

    /**
     * @param point                     Point in interface units.
     * @return                          The vanilla 640x480 point that is as far from the vanilla map's center as
     *                                  `point` is from the center of the tall map, for the map's own coordinates.
     */
    [[nodiscard]] Pointi minimapPoint(Pointi point) const;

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
    struct PlacedButton {
        Recti legacyRect;
        Recti placedRect;
    };

    /**
     * Part of the screen that vanilla code draws or hit-tests in vanilla coordinates.
     */
    struct LegacyRegion {
        Recti legacyRect;
        const Widget *widget = nullptr;
    };

    [[nodiscard]] std::vector<LegacyRegion> legacyRegions() const;

    /**
     * @param legacyPoint               Point in the vanilla layout.
     * @return                          How far the region that holds the point moved, or zero.
     */
    [[nodiscard]] Pointi regionOffset(Pointi legacyPoint) const;

    [[nodiscard]] bool isOverGameScreen(GUIWindow *window) const;

    void drawStatsPage();

    [[nodiscard]] RgbaImage composeBand(Sizei size) const;
    [[nodiscard]] RgbaImage composeRightColumn(Sizei size) const;
    [[nodiscard]] RgbaImage composeMinimapFrame() const;

 private:
    GUIWindow *_primaryWindow = nullptr;
    int _courses = 0; // Extra courses of stones in the minimap frame, 55 units each.
    bool _statsPage = false;
    GraphicsImage *_skin = nullptr; // Right panel image the frame art was composed from.
    std::unique_ptr<GraphicsImage> _minimapFrame;
    std::unordered_map<GUIButton *, PlacedButton> _buttons;

    GridLayout _bandGrid;
    GridLayout _rightGrid;
    GridLayout _sheetGrid;
    ComposedPicture _topStrip;
    ComposedPicture _leftStrip;
    ComposedPicture _band;
    ComposedPicture _rightColumn;
    GameViewport _viewport;
    ViewportIcons _viewportIcons;

    HudPanel _minimap; // The map, the compass, the frame, torchlight and wizard eye. Grows with the courses.
    HintArea _dateTime;

    HudPanel _info; // Zoom buttons, hirelings, party buff icons. The compass is the minimap's, under its frame.
    Button _zoomIn;
    Button _zoomOut;
    std::array<HirelingButton, 2> _hirelings = {HirelingButton(0), HirelingButton(1)};
    Button _npcLeft;
    Button _npcRight;

    HudPanel _lower; // Food and gold, the bookshelf, the four buttons.
    HintArea _foodHint;
    HintArea _goldHint;
    std::array<Button, 5> _tomes;
    Button _castSpell;
    Button _rest;
    Button _quickReference;
    Button _gameSettings;

    HudPanel _bandPanel; // Status bar text and the four characters.
    Label _status;
    std::array<CharacterSlot, 4> _characters = {CharacterSlot(0), CharacterSlot(1), CharacterSlot(2), CharacterSlot(3)};

    LegacyBlock _sheet; // The stats page, centered over the 3D view.
    LegacyBlock _paperdoll; // The paperdoll in the right column.
    LegacyBlock _paperdollBottom; // Food and gold under the paperdoll.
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

/**
 * @param point                         Mouse position in interface units.
 * @return                              The vanilla point for the map's own coordinates, see
 *                                      `GameScreenGui::minimapPoint()`, or `point` when the game screen isn't shown.
 */
[[nodiscard]] Pointi GameUI_MinimapPoint(Pointi point);
