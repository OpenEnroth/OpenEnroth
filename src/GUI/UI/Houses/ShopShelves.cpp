#include "ShopShelves.h"

#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"

ShopShelves::ShopShelves(std::shared_ptr<GraphicsImage> shelves) {
    setBackgroundTransparentForMouseEvents(true);
    setBackground(std::move(shelves));
    for (Picture &item : _items) {
        item.setVisible(false);
        addChild(&item, {0, 0});
    }
}

ShopShelves::~ShopShelves() = default;

void ShopShelves::setItem(int slot, std::shared_ptr<GraphicsImage> image, Pointi position) {
    _items[slot].setVisible(image != nullptr);
    _items[slot].setImage(std::move(image));
    moveChild(&_items[slot], position - LEGACY_VIEWPORT.topLeft());
}

int ShopShelves::itemAt(Pointi point) const {
    if (!isVisible())
        return -1;
    int result = -1;
    for (int i = static_cast<int>(_items.size()) - 1; i >= 0; i--) { // Wide items overlap, the last one is on top.
        if (!_items[i].isVisible() || !_items[i].rect().contains(point))
            continue;
        if (_items[i].image()->rgba()[_items[i].art().toArt(point)].a)
            return i;
        if (result < 0)
            result = i; // Thin items are hard to hit, so their whole picture reacts.
    }
    return result;
}
