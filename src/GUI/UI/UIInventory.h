#pragma once

#include "GUI/UI/InventoryView.h"
#include "GUI/UI/Paperdoll.h"
#include "GUI/UI/UISpell.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/GuiTimer.h"

class InventoryEntry;
struct CastSpellInfo;

/**
 * Window that waits for the item a spell is cast on: the active character's inventory in the middle of the 3D view
 * and the paperdoll in the right column. It shows the item for a while after the spell is cast on it.
 */
class GUIWindow_Inventory_CastSpell : public TargetedSpellUI {
 public:
    explicit GUIWindow_Inventory_CastSpell(CastSpellInfo *spellInfo);
    virtual ~GUIWindow_Inventory_CastSpell() override;

    virtual void close() override;

    virtual void updateWidgets() override;

    /**
     * Closes the window. Once the item is picked, it also ends the item's enchantment animation.
     */
    virtual void escape() override;

    /**
     * Casts the spell on an item, and closes the window in two seconds.
     *
     * @param item                      Item of the active character.
     */
    void pickItem(InventoryEntry item);

    /**
     * Calls `escape()` after a while, unless the window is closed before.
     *
     * @param delay                     Time until the call. A second call of this function starts the time over.
     */
    void escapeAfter(Duration delay);

    /**
     * @return                          Mouse position relative to the first cell of the inventory, in art pixels.
     */
    [[nodiscard]] Pointi inventoryMousePoint() const {
        return _inventory.mousePoint();
    }

    [[nodiscard]] Paperdoll *paperdoll() {
        return &_paperdoll;
    }

 private:
    InventoryView _inventory;
    Button _cancel;
    Paperdoll _paperdoll;
    GuiTimer _escapeTimer{page()};
};

/**
 * @return                              The open window of a spell cast on an item, or null.
 */
[[nodiscard]] GUIWindow_Inventory_CastSpell *enchantingWindow();
