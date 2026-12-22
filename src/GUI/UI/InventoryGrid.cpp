#include "InventoryGrid.h"

#include <memory>

#include "Application/GameConfig.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"

#include "GUI/UI/ItemGrid.h"

#include "Io/Mouse.h"

#include "Library/Signals/DeferredCalls.h"

InventoryGrid::InventoryGrid() = default;
InventoryGrid::~InventoryGrid() = default;

Pointi InventoryGrid::cellAt(Pointi point) {
    return mapToInventoryGrid(point + mouse->pickedItemOffset, Pointi(0, 0), &pParty->pPickedItem);
}

Pointi InventoryGrid::mousePoint() const {
    return mouse->position() - rect().topLeft() - _gridOrigin;
}

Recti InventoryGrid::hitRect() const {
    return vanillaHitRect(rect());
}

void InventoryGrid::paint() {
    Pointi origin = rect().topLeft() + _gridOrigin;
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        Pointi cell = cellAt(mousePoint());
        Sizei itemSize = pParty->pPickedItem.inventorySize();
        render->SetUIClipRect(Recti(origin, Sizei(_gridSize.w * 32, _gridSize.h * 32)));
        render->FillRect(Recti(origin + cell * 32, Sizei(itemSize.w * 32, itemSize.h * 32)), Color(96, 96, 96, 128));
        render->ResetUIClipRect();
    }

    if (!_entries)
        return;

    bool markUnidentified = _look == INVENTORY_GRID_ALL_MARKED || engine->config->gameplay.ShowUndentifiedItem.value();
    for (InventoryEntry entry : _entries()) {
        std::shared_ptr<GraphicsImage> texture = assets->getIcon(entry->GetIconName());
        Pointi position = origin + entry.geometry().topLeft() * 32 + Pointi(itemOffset(texture->width()), itemOffset(texture->height()));
        if (_look != INVENTORY_GRID_PLAIN) {
            drawInventoryItem(position, entry.get(), texture, markUnidentified);
        } else {
            render->DrawQuad2D(texture, position);
        }
    }
}

bool InventoryGrid::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    deferredCalls().clearInput();
    _clicked.emit();
    return true;
}
