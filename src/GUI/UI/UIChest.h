#pragma once

#include <memory>

#include "GUI/UI/GameScreen/SharedShortcuts.h"
#include "GUI/UI/GameScreen/InGameScreen.h"
#include "GUI/UI/InventoryGridWidget.h"
#include "GUI/UI/InventoryWidget.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/Shortcut.h"

/**
 * A chest over the 3D view, with the exit button over the four buttons of the right column. The active character's
 * inventory can take the chest's place.
 */
class ChestScreen : public InGameScreen {
 public:
    explicit ChestScreen(int chestId);
    virtual ~ChestScreen() override;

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
    InventoryGridWidget _items;
    InventoryWidget _inventory;
    CanvasWidget _lower;
    Button _exit;
    Shortcut _take{&_items};
    SharedShortcuts _sharedShortcuts{columnPage()};
};
