#pragma once

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/InventoryWidget.h"
#include "GUI/Widgets/PaperdollWidget.h"
#include "GUI/Widgets/RightColumnWidget.h"

#include "SpellTargetScreen.h"

class InventoryEntry;
struct Item;
struct CastSpellInfo;

/**
 * Screen that waits for the item a spell is cast on, with the active character's inventory in the middle of the 3D view
 * and the paperdoll in the right column. It shows the item for a while after the spell is cast on it.
 */
class ItemTargetScreen : public SpellTargetScreen {
 public:
    explicit ItemTargetScreen(CastSpellInfo *spellInfo);
    virtual ~ItemTargetScreen() override;

    virtual void close() override;

    virtual void updateWidgets() override;

    /**
     * Closes the screen. Once the item is picked, it also ends the item's enchantment animation.
     */
    virtual void escape() override;

    /**
     * Calls `escape()` after a while, unless the screen is closed before.
     *
     * @param delay                     Time until the call. A second call of this function starts the time over.
     */
    void escapeAfter(Duration delay);

 private:
    /**
     * Casts the spell on an item and closes the screen in two seconds, unless an item is picked already.
     *
     * @param item                      Item of the active character, or none when the click hit none.
     */
    void pickItem(InventoryEntry item);

 private:
    Item *_item = nullptr; // The picked item.
    InventoryWidget _inventory;
    Button _cancel;
    RightColumnWidget _column;
    PaperdollWidget _paperdoll;
    GuiTimer _escapeTimer{page()};
};

/**
 * @return                              The open screen of a spell cast on an item, or null.
 */
[[nodiscard]] ItemTargetScreen *enchantingScreen();
