#pragma once

#include <memory>

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/Shortcut.h"
#include "GUI/Widgets/InventoryGridWidget.h"
#include "GUI/Widgets/InventoryWidget.h"

#include "InGameScreen.h"
#include "SharedShortcuts.h"

/**
 * A chest over the 3D view, with the exit button over the four buttons of the right column. The active character's
 * inventory can take the chest's place.
 */
class ChestScreen : public InGameScreen {
 public:
    explicit ChestScreen(int chestId);
    virtual ~ChestScreen() override;

    /**
     * Closes the chest, or while the active character's inventory takes its place, shows the chest again.
     */
    virtual void escape() override;

    /**
     * Makes the character active, unless the chest is shown and they recover. A click on the active one shows their
     * inventory in the chest's place.
     */
    virtual void characterClicked(int index) override;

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
