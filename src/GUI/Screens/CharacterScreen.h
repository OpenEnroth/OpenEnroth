#pragma once

#include <optional>

#include "Engine/Objects/CharacterEnums.h"

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Widgets/AwardsPageWidget.h"
#include "GUI/Widgets/InventoryGridWidget.h"
#include "GUI/Widgets/PaperdollWidget.h"
#include "GUI/Widgets/RightColumnWidget.h"
#include "GUI/Widgets/SkillsPageWidget.h"
#include "GUI/Widgets/StatsPageWidget.h"

#include "InGameScreen.h"
#include "SharedShortcuts.h"

/**
 * The character screen over the game screen, with the stats, skills, inventory or awards page in the middle of the 3D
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
    [[nodiscard]] CharacterPage shownPage() const {
        return _page;
    }

 private:
    void setPage(CharacterPage page);
    [[nodiscard]] Button *pageTab(CharacterPage page);

    void placeDetailButton();
    void toggleRingView();

 private:
    CharacterPage _page = CHARACTER_PAGE_STATS;

    Button _around; // Takes the clicks around the page, like vanilla's button over the top left of the screen did.
    Button _statsTab;
    Button _skillsTab;
    Button _inventoryTab;
    Button _awardsTab;
    Button _exit;

    StatsPageWidget _statsPage;
    SkillsPageWidget _skillsPage;
    AwardsPageWidget _awardsPage;
    CanvasWidget _inventoryPage;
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
 * Opens the active character's inventory, or the first character's when nobody is active.
 */
void openInventory();
