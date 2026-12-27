#pragma once

#include <optional>
#include <string>

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"
#include "Engine/Objects/Inventory.h"

#include "GUI/Widgets/PopupSource.h"
#include "GUI/Widgets/ShopShelvesWidget.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"

#include "Utility/IndexedArray.h"

#include "HouseScreen.h"

struct Item;
class Time;

/**
 * Screen of a house that sells items from its shelves, a shop or a magic guild.
 */
class WaresScreen : public HouseScreen {
 public:
    explicit WaresScreen(HouseId houseId);
    virtual ~WaresScreen() override;

    virtual void updateWidgets() override;

 protected:
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;
    virtual TopicResult proprietorTopicSelected(DialogueId topic) override;

    /**
     * @param topic                     Topic of the proprietor.
     * @return                          Whether its page shows the shelves.
     */
    [[nodiscard]] virtual bool isWaresTopic(DialogueId topic) const = 0;

    /**
     * @param slot                      Slot on the shelves.
     * @return                          The item in the slot, of the wares that are shown.
     */
    [[nodiscard]] virtual Item *ware(int slot) const = 0;

    /**
     * Called for a click on an item on the shelves when the active character can act. The base class sells it to them,
     * if the party can pay for it and the character has room for it.
     *
     * @param item                      The item, which is gone from the wares when it's sold.
     */
    virtual void wareClicked(Item *item);

    /**
     * Moves an item into the active character's pack, identified. When there's no room, the character says so.
     *
     * @param item                      Item of the wares, which is gone from them when it's moved.
     * @return                          The item in the pack, or nothing when there's no room.
     */
    InventoryEntry putIntoPack(Item *item);

 private:
    /**
     * @param slot                      Slot of an item on the shelves.
     * @param size                      Size of the item's picture.
     * @return                          Where vanilla draws the picture on the 640x480 screen.
     */
    [[nodiscard]] virtual Pointi shelfPosition(int slot, Sizei size) const = 0;

    /**
     * @param item                      Item under the mouse.
     * @return                          What its popup is about, or nothing when there's none.
     */
    [[nodiscard]] virtual std::optional<PopupSubject> warePopup(Item *item) const = 0;

    /**
     * @param item                      Item under the mouse.
     * @return                          What the proprietor says about it, for `BuildDialogueString()`.
     */
    [[nodiscard]] virtual std::string warePhrase(Item *item) const = 0;

    /**
     * @return                          When the house has new wares.
     */
    [[nodiscard]] virtual Time &restockTime() const = 0;

    /**
     * Replaces all wares of the house.
     */
    virtual void restock() = 0;

    /**
     * @param slot                      Slot on the shelves that the player clicked.
     */
    void clickShelf(int slot);

    /**
     * @return                          What the proprietor says about the ware under the mouse, or when to come back
     *                                  for new ones, or nothing.
     */
    [[nodiscard]] std::optional<HouseNotice> waresNotice() const;

 private:
    ShopShelvesWidget _shelves;
};

extern const IndexedArray<int, HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_DARK_GUILD> itemAmountInShop;
