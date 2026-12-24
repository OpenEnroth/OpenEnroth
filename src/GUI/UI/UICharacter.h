#pragma once

#include <array>
#include <vector>
#include <string>
#include <memory>
#include <optional>

#include "Engine/Data/AwardEnums.h"
#include "Engine/Objects/CharacterEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/UI/InventoryGrid.h"
#include "GUI/UI/Paperdoll.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/ScrollBar.h"
#include "GUI/Widgets/WheelNotches.h"

/**
 * The character screen over the game screen: the stats, skills, inventory or awards page in the middle of the 3D
 * view, and the paperdoll in the right column. It also shows the inventory over shops.
 */
class GUIWindow_CharacterRecord : public GameScreenOverlay {
 public:
    /**
     * @param screen                    `SCREEN_CHARACTERS`, or `SCREEN_SHOP_INVENTORY` over a shop.
     * @param page                      Page to open on, or none for the page the last character screen was left on.
     */
    explicit GUIWindow_CharacterRecord(ScreenType screen, std::optional<WindowType> page = {});
    virtual ~GUIWindow_CharacterRecord() override;

    virtual void updateWidgets() override;

    /**
     * Paints the screen while there's an active character to show.
     */

    /**
     * Closes the character screen, or over a shop, goes back to the shop.
     */
    virtual void escape() override;

    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

    /**
     * Opens a page with its tab shown pressed and a click, as the tab does.
     *
     * @param page                      `WINDOW_CHARACTER_STATS`, `WINDOW_CHARACTER_SKILLS`,
     *                                  `WINDOW_CHARACTER_INVENTORY` or `WINDOW_CHARACTER_AWARDS`.
     */
    void showPage(WindowType page);

    /**
     * @return                          The open page, `WINDOW_CHARACTER_STATS`, `WINDOW_CHARACTER_SKILLS`,
     *                                  `WINDOW_CHARACTER_INVENTORY` or `WINDOW_CHARACTER_AWARDS`.
     */
    [[nodiscard]] WindowType page() const {
        return _page;
    }

    [[nodiscard]] InventoryGrid *inventoryGrid() {
        return &_inventory;
    }

    [[nodiscard]] Paperdoll *paperdoll() {
        return &_paperdoll;
    }

    /**
     * @param point                     Point in window pixels.
     * @return                          Skill of the skills page's row at the point, or `SKILL_INVALID`.
     */
    [[nodiscard]] Skill skillAt(Pointi point) const;

    /**
     * @param point                     Point in window pixels.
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

    void setPage(WindowType page);
    [[nodiscard]] Button *pageTab(WindowType page);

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
    void toggleRingView();

 private:
    ScreenType _screen = SCREEN_CHARACTERS; // `SCREEN_CHARACTERS`, or `SCREEN_SHOP_INVENTORY` over a shop.
    WindowType _page = WINDOW_CHARACTER_STATS;
    int _awardsCharacterId = -1;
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

    WheelNotches _wheelNotches; // Over the awards page.
    CanvasPanel _awardsPage;
    Label _awardsTitle;
    std::vector<std::unique_ptr<Label>> _awardLabels;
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
 * Makes the next character screen open on a page, as if the last one was left on it.
 *
 * @param page                          Page to open on.
 */
void setCharacterScreenPage(WindowType page);

/**
 * Opens the active character's inventory, for the inventory key, from the game screen or in place of a book, the
 * spellbook, the quick reference, the rest screen or a chest. Does nothing on another screen or without an active
 * character.
 */
void openInventory();

/**
 * Handles a click on the active character's paperdoll: equips or uses the item the party holds, or else picks up the
 * clicked item, or makes it the target of the spell that waits for an item. A held scroll whose spell targets an item
 * closes the character screen at once, so the call can destroy the window that holds the paperdoll.
 *
 * @param point                         Mouse position in art pixels from the paperdoll's top left corner.
 * @param clickedSlot                   Slot the paperdoll shows at the point, see `Paperdoll::slotAt()`.
 * @param ringViewShown                 Whether the paperdoll shows the close-up of the hands.
 */
void OnPaperdollLeftClick(Pointi point, ItemSlot clickedSlot, bool ringViewShown);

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

