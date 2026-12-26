#pragma once

#include <array>
#include <deque>
#include <vector>
#include <string>
#include <memory>
#include <optional>

#include "Engine/Data/AwardEnums.h"
#include "Engine/Objects/CharacterEnums.h"

#include "GUI/Screen.h"
#include "GUI/UI/GameScreen/SharedShortcuts.h"
#include "GUI/UI/GameScreen/InGameScreen.h"
#include "GUI/UI/GameScreen/RightColumnWidget.h"
#include "GUI/Widgets/Button.h"
#include "GUI/UI/InventoryGridWidget.h"
#include "GUI/UI/PaperdollWidget.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/GridWidget.h"
#include "GUI/Widgets/ScrollBar.h"
#include "GUI/Widgets/WheelNotches.h"

#include "Library/Geometry/Point.h"

/**
 * The character screen over the game screen: the stats, skills, inventory or awards page in the middle of the 3D
 * view, and the paperdoll in the right column. It also shows the inventory over shops.
 */
class CharacterScreen : public InGameScreen {
 public:
    /**
     * @param screen                    `SCREEN_CHARACTERS`, or `SCREEN_SHOP_INVENTORY` over a shop.
     * @param page                      Page to open on, or none for the page the last character screen was left on.
     */
    explicit CharacterScreen(ScreenType screen, std::optional<CharacterPage> page = {});
    virtual ~CharacterScreen() override;

    virtual void updateWidgets() override;

    /**
     * Closes the character screen, or over a shop, goes back to the shop.
     */
    virtual void escape() override;

    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

    /**
     * Opens a page with its tab shown pressed and a click, as the tab does.
     *
     * @param page                      `CHARACTER_PAGE_STATS`, `CHARACTER_PAGE_SKILLS`,
     *                                  `CHARACTER_PAGE_INVENTORY` or `CHARACTER_PAGE_AWARDS`.
     */
    void showPage(CharacterPage page);

    /**
     * @return                          The open page, `CHARACTER_PAGE_STATS`, `CHARACTER_PAGE_SKILLS`,
     *                                  `CHARACTER_PAGE_INVENTORY` or `CHARACTER_PAGE_AWARDS`.
     */
    [[nodiscard]] CharacterPage page() const {
        return _page;
    }

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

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
        int group = 0; // Weapons, magic, armor or misc.
        Button button;
        Label name;
        Label level;
    };

    /**
     * @param point                     Point in window pixels.
     * @return                          Skill of the skills page's row at the point, or `SKILL_INVALID`.
     */
    [[nodiscard]] Skill skillAt(Pointi point) const;

    /**
     * @param point                     Point in window pixels.
     * @return                          Row of the stats page at the point, see `statSubject()`, or -1.
     */
    [[nodiscard]] int statAt(Pointi point) const;

    void setUpStatsPage();
    void setUpSkillsPage();
    void setUpAwardsPage();

    void setPage(CharacterPage page);
    [[nodiscard]] Button *pageTab(CharacterPage page);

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
     * @offset 0x419100
     */
    void fillAwardsData();
    std::string getAchievedAwardsString(int idx);
    [[nodiscard]] std::unique_ptr<Label> makeAwardLabel(int index);

    void placeDetailButton();
    void toggleRingView();

 private:
    CharacterPage _page = CHARACTER_PAGE_STATS;
    int _awardsCharacterId = -1;
    int _shownAwardsStart = -1; // First award of the shown labels, or -1 when they need making.
    std::vector<AwardId> _achievedAwardsList;

    Button _around; // Takes the clicks around the page, like vanilla's button over the top left of the screen did.
    Button _statsTab;
    Button _skillsTab;
    Button _inventoryTab;
    Button _awardsTab;
    Button _exit;

    CanvasWidget _statsPage;
    Label _statsTitle;
    Label _statsSkillPoints;
    GridWidget _attributesGrid;
    GridWidget _vitalsGrid;
    GridWidget _conditionGrid;
    GridWidget _levelGrid;
    GridWidget _combatGrid;
    GridWidget _resistancesGrid;
    std::array<StatRow, 7> _attributes;
    std::array<StatRow, 3> _vitals;
    Label _condition;
    Label _quickSpell;
    std::array<StatRow, 3> _level; // Age, level and experience.
    std::array<StatRow, 4> _combat;
    std::array<StatRow, 6> _resistances;

    CanvasWidget _skillsPage;
    Label _skillsTitle;
    Label _skillsSkillPoints;
    std::array<Label, 4> _skillGroupNames;
    std::array<Label, 4> _skillGroupLevels;
    std::array<Label, 4> _noSkills;
    std::array<GridWidget, 2> _skillsGrids; // Weapons and magic, armor and misc.
    std::deque<SkillRow> _skillRows; // Of every skill, the widgets in it can't move.

    WheelNotches _wheelNotches; // Over the awards page.
    CanvasWidget _awardsPage;
    Label _awardsTitle;
    std::vector<std::unique_ptr<Label>> _awardLabels;
    ScrollBar _awardsScroll;

    InventoryGridWidget _inventory;
    RightColumnWidget _column;
    PaperdollWidget _paperdoll;
    Button _detail;
    std::optional<SharedShortcuts> _sharedShortcuts; // None over a shop, the party has to leave it first.
};

/**
 * @return                              The character screen, or null while it's closed.
 */
[[nodiscard]] CharacterScreen *characterScreen();

/**
 * Makes the next character screen open on a page, as if the last one was left on it.
 *
 * @param page                          Page to open on.
 */
void setCharacterScreenPage(CharacterPage page);

/**
 * Opens the active character's inventory. Does nothing without an active character.
 */
void openInventory();

/**
 * Handles a click on the active character's paperdoll: equips or uses the item the party holds, or else picks up the
 * clicked item, or makes it the target of the spell that waits for an item. A held scroll whose spell targets an item
 * closes the character screen.
 *
 * @param point                         Mouse position in art pixels from the paperdoll's top left corner.
 * @param clickedSlot                   Slot the paperdoll shows at the point, see `PaperdollWidget::slotAt()`.
 * @param ringViewShown                 Whether the paperdoll shows the close-up of the hands.
 */
void OnPaperdollLeftClick(Pointi point, ItemSlot clickedSlot, bool ringViewShown);

class GraphicsImage;
extern std::shared_ptr<GraphicsImage> ui_character_skills_background;
extern std::shared_ptr<GraphicsImage> ui_character_awards_background;
extern std::shared_ptr<GraphicsImage> ui_character_stats_background;
extern std::shared_ptr<GraphicsImage> ui_character_inventory_background;

