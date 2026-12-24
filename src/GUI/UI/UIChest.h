#pragma once

#include <memory>

#include "GUI/UI/GameScreen/ScreenHotkeys.h"
#include "GUI/UI/GameScreen/GameScreenOverlay.h"
#include "GUI/UI/InventoryGrid.h"
#include "GUI/UI/InventoryView.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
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
     * Shows the active character's inventory in place of the chest.
     */
    void showInventory();

    /**
     * Closes the chest, or while the active character's inventory takes its place, shows the chest again.
     */
    virtual void escape() override;

    virtual void updateWidgets() override;

    int chestId() const {
        return _chestId;
    }

 private:
    int _chestId = 0;
    std::shared_ptr<GraphicsImage> _chestArt;
    InventoryGrid _items;
    InventoryView _inventory;
    CanvasPanel _lower;
    Button _exit;
    Shortcut _take{&_items};
    ScreenHotkeys _screenHotkeys{columnPage()};
};
