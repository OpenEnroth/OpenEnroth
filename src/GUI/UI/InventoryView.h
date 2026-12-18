#pragma once

#include <memory>
#include <string>

#include "GUI/GUIEnums.h"
#include "GUI/UI/InventoryGrid.h"
#include "GUI/Widgets/Panel.h"
#include "GUI/Widgets/Picture.h"

class CharacterInventory;

/**
 * A character's inventory in a 460 by 344 view panel, or a shorter one, see `setTrimmed()`, with a strip over the row of
 * tabs the inventory art has, and unidentified items marked like next to a chest. Shops, chests and casting a spell on
 * an item show it.
 */
class InventoryView : public CanvasPanel {
 public:
    static constexpr Sizei TRIMMED_SIZE = {460, 298};

    /**
     * @param id                        Test id of the grid.
     * @param message                   Message a click on the grid posts.
     */
    InventoryView(std::string id, UIMessageType message);
    virtual ~InventoryView() override;

    void setInventory(CharacterInventory *inventory);

    /**
     * @param trimmed                   Whether the panel leaves out the top three rows of the art and all but the top
     *                                  four rows of the strip, so that the green around the cells is about as wide on
     *                                  every side, for a panel framed in a 3D view bigger than vanilla's. The panel is
     *                                  then `TRIMMED_SIZE`. Art that isn't MM7's stays whole.
     */
    void setTrimmed(bool trimmed);

    /**
     * @return                          Mouse position relative to the first cell of the inventory, in units.
     */
    [[nodiscard]] Pointi mousePoint() const {
        return _grid.mousePoint();
    }

    [[nodiscard]] InventoryGrid &grid() {
        return _grid;
    }

 private:
    Picture _art;
    Picture _strip;
    InventoryGrid _grid;
    bool _trimmed = false;
    std::shared_ptr<GraphicsImage> _trimmedArt;
};
