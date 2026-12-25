#pragma once

#include <string>

#include "GUI/GUIWindow.h"
#include "GUI/UI/UISpell.h"

class InventoryEntry;
struct CastSpellInfo;

class GUIWindow_Inventory_CastSpell : public TargetedSpellUI {
 public:
    GUIWindow_Inventory_CastSpell(Pointi position, Sizei dimensions, CastSpellInfo *spellInfo, std::string_view hint = {});

    virtual void Update() override;

    /**
     * Casts the spell on an item, and closes the window in two seconds.
     *
     * @param item                      Item of the active character.
     */
    void pickItem(InventoryEntry item);
};
