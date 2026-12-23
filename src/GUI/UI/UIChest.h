#pragma once

#include <memory>

#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/InventoryGrid.h"
#include "GUI/UI/InventoryView.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/GuiTimer.h"
#include "GUI/Widgets/Shortcut.h"

/**
 * A chest over the 3D view, with the exit button over the four buttons of the right column. The active character's
 * inventory can take the chest's place.
 */
class GUIWindow_Chest : public GameScreenOverlay {
 public:
    explicit GUIWindow_Chest(int chestId);
    virtual ~GUIWindow_Chest() override;

    /**
     * Closes the chest, or while the active character's inventory takes its place, shows the chest again.
     */
    virtual void escape() override;

    virtual void updateWidgets() override;

    virtual void fitView(Sizei viewSize) override;

    [[nodiscard]] virtual GraphicsImage *viewBackdrop() override {
        return _chestArt.get();
    }

    int chestId() const {
        return _chestId;
    }

    /**
     * @return                          The grid that shows, the chest's or the active character's inventory.
     */
    [[nodiscard]] InventoryGrid &inventoryGrid() {
        return _inventory.isVisible() ? _inventory.grid() : _items;
    }

 private:
    /**
     * Defers taking the first item, or all of them while the take-all key is held.
     */
    void takeItem();

    int _chestId = 0;
    std::shared_ptr<GraphicsImage> _chestArt;
    InventoryGrid _items;
    InventoryView _inventory;
    Button _exit;
    Shortcut _take{&_items};
    GuiTimer _takeRepeat; // Repeats `_take` while its key is held, which a gamepad's button doesn't do by itself.
};
