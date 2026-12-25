#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/Houses/ShopShelves.h"
#include "GUI/UI/InventoryView.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/Widgets/GuiTimer.h"
#include "GUI/GUIDialogues.h"

#include "Library/Geometry/Point.h"

class ShopHouseScreen : public HouseScreen {
 public:
    explicit ShopHouseScreen(HouseId houseId);
    virtual ~ShopHouseScreen() override;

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

class WeaponShopScreen : public ShopHouseScreen {
 public:
    explicit WeaponShopScreen(HouseId houseId) : ShopHouseScreen(houseId) {}
    virtual ~WeaponShopScreen() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const override;
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};

class ArmorShopScreen : public ShopHouseScreen {
 public:
    explicit ArmorShopScreen(HouseId houseId) : ShopHouseScreen(houseId) {}
    virtual ~ArmorShopScreen() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const override;
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};

class MagicAlchemyShopScreen : public ShopHouseScreen {
 public:
    explicit MagicAlchemyShopScreen(HouseId houseId) : ShopHouseScreen(houseId) {}
    virtual ~MagicAlchemyShopScreen() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const override;
};

class MagicShopScreen : public MagicAlchemyShopScreen {
 public:
    explicit MagicShopScreen(HouseId houseId) : MagicAlchemyShopScreen(houseId) {}
    virtual ~MagicShopScreen() {}

 private:
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};

class AlchemyShopScreen : public MagicAlchemyShopScreen {
 public:
    explicit AlchemyShopScreen(HouseId houseId) : MagicAlchemyShopScreen(houseId) {}
    virtual ~AlchemyShopScreen() {}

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
