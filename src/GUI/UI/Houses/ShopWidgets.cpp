#include "ShopWidgets.h"

#include <memory>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Objects/Inventory.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UICharacter.h"

ShopShelves::ShopShelves(std::shared_ptr<GraphicsImage> shelves) {
    setMouseTransparent(true);
    setBackground(std::move(shelves));
    for (Picture &item : _items)
        addChild(&item, {0, 0});
}

ShopShelves::~ShopShelves() = default;

void ShopShelves::clear() {
    for (Picture &item : _items)
        item.setVisible(false);
}

void ShopShelves::showItem(int slot, std::shared_ptr<GraphicsImage> image, Pointi position) {
    _items[slot].setImage(std::move(image));
    _items[slot].setVisible(true);
    moveChild(&_items[slot], position - LEGACY_VIEWPORT.topLeft());
}

int ShopShelves::itemAt(Pointi point) const {
    if (!isVisible())
        return -1;
    for (int i = 0; i < _items.size(); i++)
        if (_items[i].isVisible() && _items[i].rect().contains(point))
            return i;
    return -1;
}

ShopInventoryView::ShopInventoryView() {
    setMouseTransparent(true);
    setBackground(ui_leather_mm7);
    _art.setImage(ui_character_inventory_background);
    addChild(&_art, {0, 0});
    _strip.setImage(assets->getIcon("fr_strip"));
    addChild(&_strip, {0, 297});
    _grid.setId("House_Inventory");
    _grid.setMessage(UIMSG_HouseScreenClick);
    _grid.setSize({460, 344});
    _grid.setGridOrigin({6, 9});
    _grid.setLook(INVENTORY_GRID_ALL_MARKED);
    addChild(&_grid, {0, 0});
}

ShopInventoryView::~ShopInventoryView() = default;

void ShopInventoryView::setInventory(CharacterInventory *inventory) {
    _grid.setInventory(inventory);
}
