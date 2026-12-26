#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "Engine/Objects/Inventory.h"

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Widget.h"

#include "Library/Signals/Signal.h"
#include "Library/Geometry/Size.h"
#include "Library/Geometry/Point.h"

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
 * Widget with the cells of an inventory somewhere in it, 32 by 32 art pixels each, and the items in them. While the
 * party holds an item, the cells it would go to are shaded. The handler of a click gets the mouse position relative to
 * the first cell from `mousePoint()`. The status bar shows the name of the item under the mouse, and a right press
 * opens its popup.
 */
class InventoryGridWidget : public Widget, public PopupSource {
 public:
    InventoryGridWidget();
    virtual ~InventoryGridWidget() override;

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
     * @param origin                    Top left corner of the first cell in the widget.
     */
    void setGridOrigin(Pointi origin) {
        _gridOrigin = origin;
    }

    void setLook(InventoryGridLook look) {
        _look = look;
    }

    /**
     * @param uses                      Whether a right press uses the potion or the reagent that the party holds on the
     *                                  item under the mouse, see `useHeldItemOn()`. The inventory has to be the active
     *                                  character's then.
     */
    void setUsesHeldItem(bool uses) {
        _usesHeldItem = uses;
    }

    [[nodiscard]] bool usesHeldItem() const {
        return _usesHeldItem;
    }

    /**
     * @param point                     Point relative to the first cell's top left corner, in art pixels.
     * @return                          The cell where the held item's top left corner goes with the mouse at the
     *                                  point, or the cell under the point when the party holds nothing. It can be
     *                                  outside the grid.
     */
    [[nodiscard]] static Pointi cellAt(Pointi point);

    /**
     * @return                          Mouse position relative to the first cell's top left corner, in art pixels.
     */
    [[nodiscard]] Pointi mousePoint() const;

    /**
     * @return                          Signal for each press of the left mouse button on the widget.
     */
    [[nodiscard]] SignalView<> &clicked() {
        return _clicked;
    }

    /**
     * @param point                     Point in window pixels.
     * @return                          The item in the cell at the point, if any.
     */
    [[nodiscard]] InventoryEntry entryAt(Pointi point) const;

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    virtual void paint(Renderer *renderer) override;
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    std::function<std::vector<InventoryEntry>()> _entries;
    Sizei _gridSize;
    Pointi _gridOrigin;
    InventoryGridLook _look = INVENTORY_GRID_PLAIN;
    bool _usesHeldItem = false;
    Signal<> _clicked;
};
