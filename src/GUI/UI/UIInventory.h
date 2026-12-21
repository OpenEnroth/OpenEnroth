#pragma once

#include "GUI/UI/InventoryView.h"
#include "GUI/UI/Paperdoll.h"
#include "GUI/UI/UISpell.h"
#include "GUI/Widgets/Button.h"

struct CastSpellInfo;

/**
 * Window that waits for the item a spell is cast on: the active character's inventory in the middle of the 3D view
 * and the paperdoll in the right column.
 */
class GUIWindow_Inventory_CastSpell : public TargetedSpellUI {
 public:
    explicit GUIWindow_Inventory_CastSpell(CastSpellInfo *spellInfo);
    virtual ~GUIWindow_Inventory_CastSpell() override;

    virtual void Update() override;

    [[nodiscard]] virtual bool takesEscape() const override {
        return true;
    }

    /**
     * Closes the window. Once the item is picked, it also ends the item's enchantment animation.
     */
    virtual void escape() override;

    /**
     * @return                          Mouse position relative to the first cell of the inventory, in units.
     */
    [[nodiscard]] Pointi inventoryMousePoint() const {
        return _inventory.mousePoint();
    }

    [[nodiscard]] Paperdoll &paperdoll() {
        return _paperdoll;
    }

 private:
    InventoryView _inventory;
    Button _cancel;
    Paperdoll _paperdoll;
};
