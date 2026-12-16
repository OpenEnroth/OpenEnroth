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
