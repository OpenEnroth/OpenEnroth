#include "PaperdollClickWidget.h"

#include <optional>

#include "Engine/Alchemy.h"
#include "Engine/Objects/Inventory.h"

#include "GUI/UI/Popups/ItemPopup.h"

#include "PaperdollWidget.h"

std::optional<PopupSubject> PaperdollClickWidget::popupSubjectAt(Pointi point) {
    InventoryEntry entry = _paperdoll->entryAt(point);
    return entry ? inventoryItemSubject(entry.get()) : std::nullopt;
}

bool PaperdollClickWidget::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_RIGHT)
        return Button::mousePressEvent(event);
    InventoryEntry entry = _paperdoll->entryAt(event->pos);
    return entry && useHeldItemOn(entry);
}
