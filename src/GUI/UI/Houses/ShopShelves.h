#pragma once

#include <array>
#include <memory>

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Picture.h"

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
     * @param slot                      Slot in the shop.
     * @param image                     Picture of the item in the slot, or null when it's empty.
     * @param position                  Top left corner of the picture where vanilla draws it on the 640x480 screen.
     */
    void setItem(int slot, std::shared_ptr<GraphicsImage> image, Pointi position);

    /**
     * @param point                     Point in window pixels.
     * @return                          Slot of the item whose picture is at the point, or -1 when there is none.
     */
    [[nodiscard]] int itemAt(Pointi point) const;

 private:
    std::array<Picture, 12> _items;
};
