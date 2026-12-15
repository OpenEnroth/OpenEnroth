#pragma once

#include <functional>
#include <vector>

#include "Engine/Objects/Inventory.h"

#include "GUI/Widgets/Button.h"

/**
 * Button with the cells of an inventory somewhere in it, 32 by 32 units each, and the items in them. While the party
 * holds an item, the cells it would go to are shaded. The handler of the button's message finds the cell under the
 * mouse with `cellAt(mousePoint())`.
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

    /**
     * @param tinted                    Whether broken items are drawn red, and unidentified ones green when the game's
     *                                  settings ask for it, like on the inventory page.
     * @param alwaysMarkUnidentified    Whether unidentified items are drawn green whatever the settings, like next to
     *                                  a chest.
     */
    void setTinted(bool tinted, bool alwaysMarkUnidentified = false) {
        _tinted = tinted;
        _alwaysMarkUnidentified = alwaysMarkUnidentified;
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
    bool _tinted = false;
    bool _alwaysMarkUnidentified = false;
};
