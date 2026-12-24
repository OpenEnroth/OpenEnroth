#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/Houses/ShopShelves.h"
#include "GUI/UI/InventoryView.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/Widgets/GuiTimer.h"

class GUIWindow_Shop : public GUIWindow_House {
 public:
    explicit GUIWindow_Shop(HouseId houseId);
    virtual ~GUIWindow_Shop() override;

    virtual void updateWidgets() override;
    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const override;
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

    /**
     * @offset 0x4B1447
     */
    void processStealingResult(int stealingResult, int fineToAdd);

 protected:
    virtual void buildPage(HousePage *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePage &page) const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseScreenClick() override;
    virtual void playHouseGoodbyeSpeech() override;

 private:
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
    ShopShelves _shelves;
    InventoryView _inventory;
    GuiTimer _throwOutTimer{page()}; // Started when the shopkeeper bans the party.
};

class GUIWindow_WeaponShop : public GUIWindow_Shop {
 public:
    explicit GUIWindow_WeaponShop(HouseId houseId) : GUIWindow_Shop(houseId) {}
    virtual ~GUIWindow_WeaponShop() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const override;
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};

class GUIWindow_ArmorShop : public GUIWindow_Shop {
 public:
    explicit GUIWindow_ArmorShop(HouseId houseId) : GUIWindow_Shop(houseId) {}
    virtual ~GUIWindow_ArmorShop() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const override;
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};

class GUIWindow_MagicAlchemyShop : public GUIWindow_Shop {
 public:
    explicit GUIWindow_MagicAlchemyShop(HouseId houseId) : GUIWindow_Shop(houseId) {}
    virtual ~GUIWindow_MagicAlchemyShop() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const override;
};

class GUIWindow_MagicShop : public GUIWindow_MagicAlchemyShop {
 public:
    explicit GUIWindow_MagicShop(HouseId houseId) : GUIWindow_MagicAlchemyShop(houseId) {}
    virtual ~GUIWindow_MagicShop() {}

 private:
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};

class GUIWindow_AlchemyShop : public GUIWindow_MagicAlchemyShop {
 public:
    explicit GUIWindow_AlchemyShop(HouseId houseId) : GUIWindow_MagicAlchemyShop(houseId) {}
    virtual ~GUIWindow_AlchemyShop() {}

 protected:
    virtual void playHouseGoodbyeSpeech() override;

 private:
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
    [[nodiscard]] virtual std::vector<DialogueId> listItemServices() const override {
        return {DIALOGUE_SHOP_SELL, DIALOGUE_SHOP_IDENTIFY};
    }
};

extern std::array<std::shared_ptr<GraphicsImage>, 12> shop_ui_items_in_store;
extern std::array<int, 6> weaponYPos;
