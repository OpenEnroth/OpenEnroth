#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"
#include "Engine/Objects/Character.h"

#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/InventoryWidget.h"
#include "GUI/Widgets/PopupSource.h"

#include "Library/Geometry/Point.h"

#include "WaresScreen.h"

class ShopScreen : public WaresScreen {
 public:
    explicit ShopScreen(HouseId houseId);
    virtual ~ShopScreen() override;

    virtual void updateWidgets() override;
    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const override;

    /**
     * Makes the character active. The active character's inventory opens over the wares.
     */
    virtual void characterClicked(int index) override;

    /**
     * @offset 0x4B1447
     */
    void processStealingResult(StealResult stealingResult, int fineToAdd);

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult proprietorTopicSelected(DialogueId topic) override;
    virtual void playHouseGoodbyeSpeech() override;

    [[nodiscard]] virtual bool isWaresTopic(DialogueId topic) const override;
    [[nodiscard]] virtual Item *ware(int slot) const override;

    /**
     * Sells the active character the item, or lets them try to steal it.
     */
    virtual void wareClicked(Item *item) override;

 private:
    [[nodiscard]] virtual std::optional<PopupSubject> warePopup(Item *item) const override;
    [[nodiscard]] virtual std::string warePhrase(Item *item) const override;
    [[nodiscard]] virtual Time &restockTime() const override;
    virtual void restock() override;

    /**
     * Sells, identifies or repairs the active character's item under the mouse, or moves it on the page that shows the
     * inventory.
     */
    void clickInventory();

    /**
     * Has the active character try to steal an item of the shop.
     *
     * @param item                      The item, which is gone from the shop when it's stolen.
     */
    void stealItem(Item *item);

    /**
     * @return                          What the shopkeeper says about buying, identifying or repairing the item under
     *                                  the mouse, or none when that's no item for the service.
     */
    [[nodiscard]] std::optional<HouseNotice> serviceNotice() const;

    /**
     * @return                          The active character's item under the mouse in the shop's inventory screens.
     */
    [[nodiscard]] InventoryEntry inventoryEntryUnderMouse() const;

    virtual void generateShopItems(bool isSpecial) = 0;
    virtual std::vector<DialogueId> listShopLearnableSkills() = 0;

    /**
     * @return                          Topics of what the shop does with the party's own items.
     */
    [[nodiscard]] virtual std::vector<DialogueId> listItemServices() const {
        return {DIALOGUE_SHOP_SELL, DIALOGUE_SHOP_IDENTIFY, DIALOGUE_SHOP_REPAIR};
    }

 private:
    InventoryWidget _inventory;
    GuiTimer _throwOutTimer{page()}; // Started when the shopkeeper bans the party.
};
