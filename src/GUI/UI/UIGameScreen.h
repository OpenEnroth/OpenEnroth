#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/ComposedPicture.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/LegacyBlock.h"

#include "Library/Layout/LeafBox.h"

class GraphicsImage;

/**
 * The 3D view of the game screen. `pViewport` and the viewport's click button follow its rectangle.
 */
class GameViewport : public Widget {
 public:
    explicit GameViewport(GUIButton *button);

    virtual void placed() override;
    virtual void unplaced() override;

 private:
    GUIButton *_button = nullptr;
    Recti _legacyButtonRect;
};

/**
 * Game screen in the resizable interface. The frame grows around the 3D view: the top and left strips repeat, the
 * minimap grows by courses of stones, a plaque takes what is left of the right column, and the portraits stay
 * centered on a band of slab with bays. Each rigid block of the vanilla screen is drawn by the vanilla code under an
 * offset, and the buttons of the primary window and of the windows over it are moved with the block they are in.
 */
class GameScreenGui : public Gui {
 public:
    explicit GameScreenGui(GUIWindow *primaryWindow);
    virtual ~GameScreenGui() override;

    /**
     * Draws the frame and its blocks, in the order the vanilla HUD is drawn.
     */
    void draw();

    /**
     * Draws the food and gold counters, which vanilla draws after the windows.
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
     * @return                          The point of the vanilla 640x480 layout that shows the same part of a block,
     *                                  for code that hit-tests against literal coordinates. A point over the tall
     *                                  minimap lands on the vanilla map, a point outside every block is `(-1, -1)`.
     */
    [[nodiscard]] Pointi legacyPoint(Pointi point) const;

    /**
     * @param point                     Point in interface units.
     * @return                          The vanilla 640x480 point that is as far from the vanilla map's center as
     *                                  `point` is from the center of the tall map, for the map's own coordinates.
     */
    [[nodiscard]] Pointi minimapPoint(Pointi point) const;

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
     * @param legacyPoint               Point in the vanilla layout.
     * @return                          Offset of the block that holds the point, or zero.
     */
    [[nodiscard]] Pointi blockOffset(Pointi legacyPoint) const;

    [[nodiscard]] bool isOverGameScreen(GUIWindow *window) const;

    /**
     * @return                          The blocks that are shown, the ones of the game or the ones of the stats page.
     */
    [[nodiscard]] std::vector<const LegacyBlock *> visibleBlocks() const;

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
    LegacyBlock _minimap; // Map, torchlight and wizard eye. Grows with the courses.
    LegacyBlock _info; // Compass row, hirelings, buff icons.
    LegacyBlock _lower; // Food and gold, the bookshelf, the four buttons.
    LegacyBlock _portraits; // Status bar text and the four portraits.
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

    /**
     * Creates the widget tree. The buttons have to be there, so this is called once they are created.
     */
    void createGui();

 private:
    std::unique_ptr<GameScreenGui> _gui;
};

/**
 * @param point                         Mouse position in interface units.
 * @return                              The point of the vanilla game screen it is over when the game screen is in the
 *                                      resizable layout, see `GameScreenGui::legacyPoint()`, or `point` otherwise.
 */
[[nodiscard]] Pointi GameUI_LegacyPoint(Pointi point);

/**
 * @param point                         Mouse position in interface units.
 * @return                              The vanilla point for the map's own coordinates, see
 *                                      `GameScreenGui::minimapPoint()`, or `point` when the game screen isn't in the
 *                                      resizable layout.
 */
[[nodiscard]] Pointi GameUI_MinimapPoint(Pointi point);
