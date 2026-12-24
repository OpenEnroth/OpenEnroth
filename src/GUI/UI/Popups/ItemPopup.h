#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupBox.h"
#include "GUI/UI/Popups/PopupSource.h"

struct Item;

/**
 * Popup of an item with what the party knows about it. A broken or an unidentified item shows only its name and
 * picture.
 */
class ItemPopup : public PopupBox {
 public:
    explicit ItemPopup(const Item &item);
    virtual ~ItemPopup() override;

 private:
    void addDetails(const Item &item);
};

/**
 * @param item                          Item, which has to live while its popup can open.
 * @return                              Subject with the popup of the item, or nothing for an empty slot. The active
 *                                      character identifies and repairs the item as the popup opens, see
 *                                      `Party::inspectItem()`.
 */
[[nodiscard]] std::optional<PopupSubject> itemSubject(Item *item);

/**
 * @param item                          Item in an inventory or a chest, which has to live while its popup can open.
 * @return                              Same as `itemSubject()`, but the popup says that the active character is in no
 *                                      condition to identify items if they can't act.
 */
[[nodiscard]] std::optional<PopupSubject> inventoryItemSubject(Item *item);
