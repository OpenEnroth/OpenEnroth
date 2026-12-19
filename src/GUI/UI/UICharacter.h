#pragma once

#include <array>
#include <vector>
#include <string>
#include <string_view>
#include <memory>

#include "Engine/HitMap.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Objects/CharacterEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/UI/InventoryGrid.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Panel.h"
#include "GUI/Widgets/ScrollBar.h"

/**
 * A character's paperdoll: the doll in its equipment, or the close-up of its hands with the rings, the amulet and the
 * gauntlets. The widget is the doll's background picture, and it tells what's at a point the way it was last drawn.
 * Clicks go to a button over it, `clickArea()`.
 */
class Paperdoll : public Widget {
 public:
    Paperdoll();
    virtual ~Paperdoll() override;

    /**
     * Puts the paperdoll under the frame of a window's right column, and its click area over the frame. Call after
     * `CharacterUI_LoadPaperdollTextures()`.
     *
     * @param columnWindow              The window's panel under the column's frame.
     * @param columnTop                 The window's panel at the top of the column.
     * @param clickId                   Id of the click area, for tests.
     */
    void addTo(CanvasPanel &columnWindow, CanvasPanel &columnTop, std::string_view clickId);

    [[nodiscard]] Button &clickArea() {
        return _clickArea;
    }

    /**
     * @param character                 Character whose paperdoll to draw.
     */
    void setCharacter(Character *character) {
        _character = character;
    }

    /**
     * @param shown                     Whether to show the close-up of the hands.
     */
    void setRingsShown(bool shown) {
        _ringsShown = shown;
    }
    [[nodiscard]] bool ringsShown() const {
        return _ringsShown;
    }

    /**
     * @return                          Mouse position in units from the widget's top left corner.
     */
    [[nodiscard]] Pointi mousePoint() const;

    /**
     * @param point                     Point in units from the widget's top left corner.
     * @return                          Slot of the equipped item drawn at the point. On the close-up of the hands it's
     *                                  the slot of the ring, amulet or gauntlets cell at the point, empty or not.
     *                                  `ITEM_SLOT_INVALID` when there's none.
     */
    [[nodiscard]] ItemSlot slotAt(Pointi point) const;

    /**
     * @param point                     Point in units from the widget's top left corner.
     * @return                          Whether the point is over the doll's left hand, where a dagger or a sword
     *                                  dropped on the doll goes into the off hand.
     */
    [[nodiscard]] static bool isOverOffHand(Pointi point);

    virtual void paint() override;

 private:
    Character *_character = nullptr;
    bool _ringsShown = false;
    bool _drawnWithRings = false; // What the last paint showed, which `slotAt()` answers for.
    HitMap<int> _hitMap; // Inventory indices of the items on the doll, in units from the widget's top left corner.
    Button _clickArea;
};

/**
 * The character screen over the game screen: the stats, skills, inventory or awards page in the middle of the 3D
 * view, and the paperdoll in the right column. It also shows the inventory over shops.
 */
class GUIWindow_CharacterRecord : public GameScreenOverlay {
 public:
    explicit GUIWindow_CharacterRecord(ScreenType screen);
    virtual ~GUIWindow_CharacterRecord() override;

    virtual void Update() override;

    void ShowStatsTab();
    void ShowSkillsTab();
    void ShowInventoryTab();
    void ShowAwardsTab();
    void ToggleRingsOverlay();
    void clickAwardsUp();
    void clickAwardsDown();

    /**
     * @param position                  Scroll position the scroll bar was clicked at.
     */
    void clickAwardsScroll(int position);

    [[nodiscard]] InventoryGrid &inventoryGrid() {
        return _inventory;
    }

    [[nodiscard]] Paperdoll &paperdoll() {
        return _paperdoll;
    }

    /**
     * @param point                     Point in interface units.
     * @return                          Row of the stats page at the point, numbered down the left boxes, then down
     *                                  the right ones, then the skill points, or -1.
     */
    [[nodiscard]] int statAt(Pointi point) const;

 private:
    /**
     * Row of the stats page: a name, and a value with its maximum around a slash in columns that line up between rows,
     * or a value right-aligned across them.
     */
    struct StatRow {
        Label name;
        Label value;
        Label slash;
        Label maximum;
        Label wide;
    };

    /**
     * Row of the skills page: a button over the skill's name and level.
     */
    struct SkillRow {
        Skill skill = SKILL_INVALID;
        std::unique_ptr<Button> button;
        std::unique_ptr<Label> name;
        std::unique_ptr<Label> level;
    };

    void setUpStatsPage();
    void setUpSkillsPage();
    void setUpAwardsPage();

    void updateStatsPage(Character &character);

    /**
     * @offset 0x419719
     *
     * @param character                 Whose skills the page shows.
     */
    void updateSkillsPage(const Character &character);

    /**
     * @offset 0x41A000
     */
    void updateAwardsPage();

    /**
     * Makes the skills page's rows for the active character's skills.
     */
    void createSkillRows();
    void releaseSkillRows();

    /**
     * @offset 0x419100
     */
    void fillAwardsData();
    std::string getAchievedAwardsString(int idx);

    void placeDetailButton();

 private:
    int _awardsCharacterId = -1;
    int _startAwardElem = 0;
    int _shownAwardsStart = -1; // First award of the shown labels, or -1 when they need making.
    std::vector<AwardId> _achievedAwardsList;
    int _skillsCharacterId = -1; // Whose skill rows are made, or -1.

    Button _around; // Takes the clicks around the page, like vanilla's button over the top left of the screen did.
    Button _statsTab;
    Button _skillsTab;
    Button _inventoryTab;
    Button _awardsTab;
    Button _exit;

    CanvasPanel _statsPage;
    Label _statsTitle;
    Label _statsSkillPoints;
    GridPanel _attributesGrid;
    GridPanel _vitalsGrid;
    GridPanel _conditionGrid;
    GridPanel _levelGrid;
    GridPanel _combatGrid;
    GridPanel _resistancesGrid;
    std::array<StatRow, 7> _attributes;
    std::array<StatRow, 3> _vitals;
    Label _condition;
    Label _quickSpell;
    std::array<StatRow, 3> _level; // Age, level and experience.
    std::array<StatRow, 4> _combat;
    std::array<StatRow, 6> _resistances;

    CanvasPanel _skillsPage;
    Label _skillsTitle;
    Label _skillsSkillPoints;
    std::array<Label, 4> _skillGroupNames;
    std::array<Label, 4> _skillGroupLevels;
    std::array<Label, 4> _noSkills;
    std::vector<SkillRow> _skillRows;

    CanvasPanel _awardsPage;
    Label _awardsTitle;
    std::vector<std::unique_ptr<Label>> _awardLabels;
    Button _awardsUp;
    Button _awardsDown;
    ScrollBar _awardsScroll;

    InventoryGrid _inventory;
    Paperdoll _paperdoll;
    Button _detail;
};

/**
 * @return                              The character screen. Should only be called when it's open.
 */
GUIWindow_CharacterRecord *characterRecord();

/**
 * @return                              Paperdoll of the open character screen or of the window that waits for the item
 *                                      a spell is cast on, or null when neither is open.
 */
Paperdoll *shownPaperdoll();

class GraphicsImage;
extern std::shared_ptr<GraphicsImage> ui_character_skills_background;
extern std::shared_ptr<GraphicsImage> ui_character_awards_background;
extern std::shared_ptr<GraphicsImage> ui_character_stats_background;
extern std::shared_ptr<GraphicsImage> ui_character_inventory_background;
extern std::shared_ptr<GraphicsImage> ui_character_inventory_paperdoll_background;

extern std::array<std::shared_ptr<GraphicsImage>, 16> paperdoll_dbrds;
