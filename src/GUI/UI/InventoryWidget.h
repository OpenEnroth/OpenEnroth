#pragma once

#include <memory>
#include <string>

#include "GUI/UI/InventoryGridWidget.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/ImageWidget.h"

class CharacterInventory;

/**
 * A character's inventory in a 460 by 344 view panel, or a shorter one, see `setTrimmed()`, with a strip over the row
 * of tabs the inventory art has, and unidentified items always marked. Shops, chests and casting a spell on an item
 * show it.
 */
class InventoryWidget : public CanvasWidget {
 public:
    static constexpr Sizei TRIMMED_SIZE = {460, 298};

    /**
     * @param id                        Test id of the grid.
     */
    explicit InventoryWidget(std::string id);
    virtual ~InventoryWidget() override;

    void setInventory(CharacterInventory *inventory);

    /**
     * @param trimmed                   Whether the panel leaves out the top three rows of the art and all but the top
     *                                  four rows of the strip, so that the green around the cells is about as wide on
     *                                  every side, for a panel framed in a 3D view bigger than vanilla's. The panel is
     *                                  then `TRIMMED_SIZE`. Art that isn't MM7's stays whole.
     */
    void setTrimmed(bool trimmed);

    /**
     * @return                          Mouse position relative to the first cell of the inventory, in art pixels.
     */
    [[nodiscard]] Pointi mousePoint() const {
        return _grid.mousePoint();
    }

    [[nodiscard]] InventoryGridWidget *grid() {
        return &_grid;
    }

    [[nodiscard]] const InventoryGridWidget *grid() const {
        return &_grid;
    }

 private:
    ImageWidget _art;
    ImageWidget _strip;
    InventoryGridWidget _grid;
    bool _trimmed = false;
    std::shared_ptr<GraphicsImage> _trimmedArt;
};
