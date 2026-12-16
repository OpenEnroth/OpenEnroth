#include "InventoryView.h"

#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Objects/Inventory.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UICharacter.h"

InventoryView::InventoryView(std::string id, UIMessageType message) {
    setMouseTransparent(true);
    setBackground(ui_leather_mm7);
    _art.setImage(ui_character_inventory_background);
    addChild(&_art, {0, 0});
    _strip.setImage(assets->getIcon("fr_strip"));
    addChild(&_strip, {0, 297});
    _grid.setId(std::move(id));
    _grid.setMessage(message);
    _grid.setSize({460, 344});
    _grid.setGridOrigin({6, 9});
    _grid.setLook(INVENTORY_GRID_ALL_MARKED);
    addChild(&_grid, {0, 0});
}

InventoryView::~InventoryView() = default;

void InventoryView::setInventory(CharacterInventory *inventory) {
    _grid.setInventory(inventory);
}
