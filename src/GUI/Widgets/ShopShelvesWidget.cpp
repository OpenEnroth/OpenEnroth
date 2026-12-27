#include "ShopShelvesWidget.h"

#include <memory>
#include <optional>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"

#include "Io/Mouse.h"

#include "Utility/IndexedArray.h"

static constexpr IndexedArray<const char *, HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_MIRRORED_PATH_GUILD> shelvesImageNames = {{
    {HOUSE_TYPE_WEAPON_SHOP,           "WEPNTABL"},
    {HOUSE_TYPE_ARMOR_SHOP,            "ARMORY"},
    {HOUSE_TYPE_MAGIC_SHOP,            "MAGSHELF"},
    {HOUSE_TYPE_ALCHEMY_SHOP,          "MAGSHELF"},
    {HOUSE_TYPE_FIRE_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_AIR_GUILD,             "MAGSHELF"},
    {HOUSE_TYPE_WATER_GUILD,           "MAGSHELF"},
    {HOUSE_TYPE_EARTH_GUILD,           "MAGSHELF"},
    {HOUSE_TYPE_SPIRIT_GUILD,          "MAGSHELF"},
    {HOUSE_TYPE_MIND_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_BODY_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_LIGHT_GUILD,           "MAGSHELF"},
    {HOUSE_TYPE_DARK_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_ELEMENTAL_GUILD,       "MAGSHELF"},
    {HOUSE_TYPE_SELF_GUILD,            "MAGSHELF"},
    {HOUSE_TYPE_MIRRORED_PATH_GUILD,   "MAGSHELF"}
}};

ShopShelvesWidget::ShopShelvesWidget(HouseType type) {
    setId("House_Shelves");
    setBackground(assets->getIcon(shelvesImageNames[type]));
    for (int i = 0; i < _items.size(); i++) {
        _items[i].setId(fmt::format("House_Ware{}", i));
        _items[i].setVisible(false);
        addChild(&_items[i], {0, 0});
    }
}

ShopShelvesWidget::~ShopShelvesWidget() = default;

void ShopShelvesWidget::setItem(int slot, std::shared_ptr<GraphicsImage> image, Pointi position) {
    _items[slot].setVisible(image != nullptr);
    _items[slot].setImage(std::move(image));
    moveChild(&_items[slot], position - LEGACY_VIEWPORT.topLeft());
}

int ShopShelvesWidget::hoveredItem() const {
    return itemAt(mouse->position());
}

std::optional<PopupSubject> ShopShelvesWidget::popupSubjectAt(Pointi point) {
    int slot = itemAt(point);
    return slot >= 0 && _itemSubject ? _itemSubject(slot) : std::nullopt;
}

bool ShopShelvesWidget::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_LEFT)
        return false;
    if (int slot = itemAt(event->pos); slot >= 0)
        _itemClicked.emit(slot);
    return true;
}

int ShopShelvesWidget::itemAt(Pointi point) const {
    if (!isVisible())
        return -1;
    int result = -1;
    for (int i = static_cast<int>(_items.size()) - 1; i >= 0; i--) { // Wide items overlap, the last one is on top.
        if (!_items[i].isVisible() || !_items[i].rect().contains(point))
            continue;
        const RgbaImage &image = _items[i].image()->rgba();
        Pointi pixel = _items[i].art().toArt(point);
        if (image.geometry().contains(pixel) && image[pixel].a) // Rounding can make the rectangle a pixel larger than the picture, and a new picture gets its own only at the next layout.
            return i;
        if (result < 0)
            result = i; // Thin items are hard to hit, so their whole picture reacts.
    }
    return result;
}
