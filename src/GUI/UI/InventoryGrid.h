#pragma once

#include <functional>
#include <vector>

#include "Engine/Objects/Inventory.h"

#include "GUI/Widgets/Button.h"

/**
 * How an inventory grid draws its items.
 */
enum class InventoryGridLook {
    INVENTORY_GRID_PLAIN,           // The items' images as they are, like in a chest.
    INVENTORY_GRID_MARKED,          // Enchantments animated, broken items red, and unidentified ones green when the
                                    // game's settings ask for it, like on the inventory page.
    INVENTORY_GRID_ALL_MARKED,      // Marked, with unidentified items always green, like next to a chest or a shop.
};
using enum InventoryGridLook;

/**
 * Button with the cells of an inventory somewhere in it, 32 by 32 units each, and the items in them. While the party
 * holds an item, the cells it would go to are shaded. The handler of the button's message gets the mouse position
 * relative to the first cell from `mousePoint()`.
 */
class InventoryGrid : public Button {
 public:
    InventoryGrid();
    virtual ~InventoryGrid() override;

    /**
     * @param inventory                 Inventory to show, which has to live while it's shown. Only the items in its
     *                                  grid are drawn.
     */
    template<class InventoryType>
    void setInventory(InventoryType *inventory) {
        _gridSize = inventory->gridSize();
        _entries = [inventory] {
            std::vector<InventoryEntry> result;
            for (InventoryEntry entry : inventory->entries())
                if (entry.zone() == INVENTORY_ZONE_GRID)
                    result.push_back(entry);
            return result;
        };
    }

    /**
     * @param origin                    Top left corner of the first cell in the button.
     */
    void setGridOrigin(Pointi origin) {
        _gridOrigin = origin;
    }

    void setLook(InventoryGridLook look) {
        _look = look;
    }

    /**
     * @param point                     Point relative to the first cell's top left corner, in units.
     * @return                          The cell where the held item's top left corner goes with the mouse at the
     *                                  point, or the cell under the point when the party holds nothing. It can be
     *                                  outside the grid.
     */
    [[nodiscard]] static Pointi cellAt(Pointi point);

    /**
     * @return                          Mouse position relative to the first cell's top left corner, in units.
     */
    [[nodiscard]] Pointi mousePoint() const;

    virtual void paint() override;

 private:
    std::function<std::vector<InventoryEntry>()> _entries;
    Sizei _gridSize;
    Pointi _gridOrigin;
    InventoryGridLook _look = INVENTORY_GRID_PLAIN;
};
