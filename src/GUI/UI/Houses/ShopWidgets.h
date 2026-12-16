#pragma once

#include <array>
#include <memory>

#include "GUI/UI/InventoryGrid.h"
#include "GUI/Widgets/Panel.h"
#include "GUI/Widgets/Picture.h"

class CharacterInventory;
class GraphicsImage;

/**
 * The shelves of a shop or a guild in a 460 by 344 view panel, with the items on them where vanilla draws them.
 */
class ShopShelves : public CanvasPanel {
 public:
    /**
     * @param shelves                   Picture of the empty shelves.
     */
    explicit ShopShelves(std::shared_ptr<GraphicsImage> shelves);
    virtual ~ShopShelves() override;

    /**
     * Takes all items off the shelves.
     */
    void clear();

    /**
     * Puts an item on the shelves.
     *
     * @param slot                      Slot of the item in the shop.
     * @param image                     Picture of the item.
     * @param position                  Top left corner of the picture where vanilla draws it on the 640x480 screen.
     */
    void showItem(int slot, std::shared_ptr<GraphicsImage> image, Pointi position);

    /**
     * @param point                     Point in units.
     * @return                          Slot of the item whose picture is at the point, or -1 when there is none.
     */
    [[nodiscard]] int itemAt(Pointi point) const;

 private:
    std::array<Picture, 12> _items;
};

/**
 * The active character's inventory that a shop shows in a 460 by 344 view panel, on leather, with a strip over the row
 * of tabs the inventory art has. A click on it posts `UIMSG_HouseScreenClick`.
 */
class ShopInventoryView : public CanvasPanel {
 public:
    ShopInventoryView();
    virtual ~ShopInventoryView() override;

    void setInventory(CharacterInventory *inventory);

    /**
     * @return                          Mouse position relative to the first cell of the inventory, in units.
     */
    [[nodiscard]] Pointi mousePoint() const {
        return _grid.mousePoint();
    }

    [[nodiscard]] Button &button() {
        return _grid;
    }

 private:
    Picture _art;
    Picture _strip;
    InventoryGrid _grid;
};
