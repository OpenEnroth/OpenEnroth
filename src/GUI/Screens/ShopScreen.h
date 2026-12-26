#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/GUIDialogues.h"
#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/InventoryWidget.h"
#include "GUI/Widgets/ShopShelvesWidget.h"

#include "Library/Geometry/Point.h"

#include "HouseScreen.h"

class ShopScreen : public HouseScreen {
 public:
    explicit ShopScreen(HouseId houseId);
    virtual ~ShopScreen() override;

    virtual void updateWidgets() override;
    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const override;

    /**
     * @offset 0x4B1447
     */
    void processStealingResult(int stealingResult, int fineToAdd);

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId topic) override;
    virtual void playHouseGoodbyeSpeech() override;

 private:
    /**
     * Sells, identifies or repairs the active character's item under the mouse, or moves it on the page that shows the
     * inventory.
     */
    void clickInventory();

    /**
     * Sells the active character an item of the shop, or lets them try to steal it.
     *
     * @param slot                      Slot of the item on the shelves.
     */
    void buyItem(int slot);

    /**
     * @return                          What the shopkeeper says about the wares: about the one under the mouse, or when
     *                                  to come back for new ones.
     */
    [[nodiscard]] std::optional<HouseNotice> waresNotice() const;

    /**
     * @return                          What the shopkeeper says about buying, identifying or repairing the item under
     *                                  the mouse, or none when that's no item for the service.
     */
    [[nodiscard]] std::optional<HouseNotice> serviceNotice() const;

    /**
     * @return                          The active character's item under the mouse in the shop's inventory screens.
     */
    [[nodiscard]] InventoryEntry inventoryEntryUnderMouse() const;

    /**
     * @param slot                      Slot on the shelves.
     * @return                          The shop's item in the slot, of the wares that are shown.
     */
    [[nodiscard]] Item *shopItem(int slot) const;

    /**
     * @param slot                      Slot of an item on the shelves, whose picture is `shop_ui_items_in_store[slot]`.
     * @return                          Where vanilla draws the item's picture on the 640x480 screen.
     */
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const = 0;

    virtual void generateShopItems(bool isSpecial) = 0;
    virtual std::vector<DialogueId> listShopLearnableSkills() = 0;

    /**
     * @return                          Topics of what the shop does with the party's own items.
     */
    [[nodiscard]] virtual std::vector<DialogueId> listItemServices() const {
        return {DIALOGUE_SHOP_SELL, DIALOGUE_SHOP_IDENTIFY, DIALOGUE_SHOP_REPAIR};
    }

 private:
    ShopShelvesWidget _shelves;
    InventoryWidget _inventory;
    GuiTimer _throwOutTimer{page()}; // Started when the shopkeeper bans the party.
};

extern std::array<std::shared_ptr<GraphicsImage>, 12> shop_ui_items_in_store;
extern std::array<int, 6> weaponYPos;
