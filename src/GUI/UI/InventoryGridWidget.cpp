#include "InventoryGridWidget.h"

#include <memory>
#include <optional>
#include <string>

#include "Application/GameConfig.h"

#include "Engine/Alchemy.h"
#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"

#include "GUI/UI/ItemGrid.h"
#include "GUI/UI/Popups/ItemPopup.h"

#include "Io/Mouse.h"

InventoryGridWidget::InventoryGridWidget() {
    setHintFunction([this] {
        InventoryEntry entry = entryAt(mouse->position());
        return entry ? entry->GetDisplayName() : std::string();
    });
}

InventoryGridWidget::~InventoryGridWidget() = default;

Pointi InventoryGridWidget::cellAt(Pointi point) {
    return mapToInventoryGrid(point + mouse->pickedItemOffset, Pointi(0, 0), &pParty->pPickedItem);
}

Pointi InventoryGridWidget::mousePoint() const {
    return art().toArt(mouse->position()) - _gridOrigin;
}

InventoryEntry InventoryGridWidget::entryAt(Pointi point) const {
    if (!_entries)
        return {};

    Pointi cell = mapToInventoryGrid(art().toArt(point) - _gridOrigin, Pointi(0, 0));
    for (InventoryEntry entry : _entries())
        if (entry.geometry().contains(cell))
            return entry;
    return {};
}

std::optional<PopupSubject> InventoryGridWidget::popupSubjectAt(Pointi point) {
    InventoryEntry entry = entryAt(point);
    return entry ? inventoryItemSubject(entry.get()) : std::nullopt;
}

void InventoryGridWidget::paint(Renderer *renderer) {
    ArtScale cells = art().translated(_gridOrigin);
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        Pointi cell = cellAt(mousePoint());
        Sizei itemSize = pParty->pPickedItem.inventorySize();
        renderer->SetUIClipRect(cells.rect(Pointi(), Sizei(_gridSize.w * 32, _gridSize.h * 32)));
        renderer->FillRect(cells.rect(cell * 32, Sizei(itemSize.w * 32, itemSize.h * 32)), Color(96, 96, 96, 128));
        renderer->ResetUIClipRect();
    }

    if (!_entries)
        return;

    bool markUnidentified = _look == INVENTORY_GRID_ALL_MARKED || engine->config->gameplay.ShowUndentifiedItem.value();
    for (InventoryEntry entry : _entries()) {
        std::shared_ptr<GraphicsImage> texture = assets->getIcon(entry->GetIconName());
        Pointi position = entry.geometry().topLeft() * 32 + Pointi(itemOffset(texture->width()), itemOffset(texture->height()));
        if (_look != INVENTORY_GRID_PLAIN) {
            drawInventoryItem(cells.translated(position), entry.get(), texture, markUnidentified);
        } else {
            renderer->DrawQuad2D(texture, cells.rect(position, texture->size()));
        }
    }
}

bool InventoryGridWidget::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button == BUTTON_RIGHT && _usesHeldItem) {
        InventoryEntry entry = entryAt(event->pos);
        return entry && useHeldItemOn(entry);
    }
    if (event->button != BUTTON_LEFT)
        return false;
    _clicked.emit();
    return true;
}
