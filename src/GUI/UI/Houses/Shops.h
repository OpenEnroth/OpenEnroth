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

    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void updateDialogueOnEscape() override;
    virtual void houseScreenClick() override;
    virtual void playHouseGoodbyeSpeech() override;
    virtual void showItemPopup() override;

    /**
     * @offset 0x4B1447
     */
    void processStealingResult(int stealingResult, int fineToAdd);

 protected:
    /**
     * @return                          Mouse position relative to the first cell of the active character's inventory
     *                                  that the shop shows, in art pixels.
     */
    [[nodiscard]] Pointi inventoryMousePoint() const;

    [[nodiscard]] virtual bool showsProprietorTopics() const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual void hideSceneContent() override;
    virtual void fitView(Sizei viewSize) override;

 private:
    void mainDialogue();
    void displayEquipmentDialogue();
    void sellDialogue();
    void identifyDialogue();
    void repairDialogue();
    void shopWaresDialogue(bool isSpecial);
    void showInventory();

    /**
     * @return                          The active character's item under the mouse in the shop's inventory screens.
     */
    [[nodiscard]] InventoryEntry inventoryEntryUnderMouse() const;

    /**
     * @param slot                      Slot on the shelves.
     * @param isSpecial                 Whether it's a slot of the special wares.
     * @return                          The shop's item in the slot.
     */
    [[nodiscard]] Item *shopItem(int slot, bool isSpecial) const;

    /**
     * @param slot                      Slot of an item on the shelves, whose picture is `shop_ui_items_in_store[slot]`.
     * @return                          Where vanilla draws the item's picture on the 640x480 screen.
     */
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const = 0;

    virtual void generateShopItems(bool isSpecial) = 0;
    virtual std::vector<DialogueId> listShopLearnableSkills() = 0;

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

    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void playHouseGoodbyeSpeech() override;

 private:
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};

extern std::array<std::shared_ptr<GraphicsImage>, 12> shop_ui_items_in_store;
extern std::array<int, 6> weaponYPos;
