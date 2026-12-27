#include "InventoryWidget.h"

#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Objects/Inventory.h"

#include "GUI/Toolkit/FrameArt.h"

#include "InterfaceArt.h"

static constexpr Sizei WHOLE_SIZE = VIEW_OPENING_SIZE;
static constexpr int STRIP_TOP = 297; // The strip starts right under the cells.
static constexpr int TRIMMED_TOP = 3; // About three pixels more green above the cells than beside them.
static constexpr int TRIMMED_STRIP = 4; // The strip's light top line and three rows of green.
static_assert(InventoryWidget::TRIMMED_SIZE == Sizei(WHOLE_SIZE.w, STRIP_TOP - TRIMMED_TOP + TRIMMED_STRIP));

InventoryWidget::InventoryWidget(std::string id) {
    setBackgroundTransparentForMouseEvents(true);
    setBackground(ui_leather_mm7); // Shows around MM6's smaller art.
    _art.setImage(ui_character_inventory_background);
    addChild(&_art, {0, 0});
    _strip.setImage(assets->getIcon("fr_strip"));
    addChild(&_strip, {0, STRIP_TOP});
    _grid.setId(std::move(id));
    _grid.setFixedSize(WHOLE_SIZE);
    _grid.setGridOrigin({6, 9});
    _grid.setLook(INVENTORY_GRID_ALL_MARKED); // TODO(captainurist): vanilla MM7 marks all unidentified items only in shops. Chests and item spells should follow the setting.
    addChild(&_grid, {0, 0});
}

InventoryWidget::~InventoryWidget() = default;

void InventoryWidget::setInventory(CharacterInventory *inventory) {
    _grid.setInventory(inventory);
}

void InventoryWidget::setTrimmed(bool trimmed) {
    if (trimmed && !_trimmedArt) {
        RgbaImage &art = ui_character_inventory_background->rgba();
        RgbaImage &strip = _strip.image()->rgba();
        if (art.size() == WHOLE_SIZE && strip.width() == WHOLE_SIZE.w && strip.height() >= TRIMMED_STRIP) { // MM6 and MM8 have art of other sizes and no strip.
            RgbaImage image = cropImage(art, Recti(Pointi(0, TRIMMED_TOP), TRIMMED_SIZE));
            pasteImage(&image, cropImage(strip, Recti(0, 0, WHOLE_SIZE.w, TRIMMED_STRIP)), Pointi(0, STRIP_TOP - TRIMMED_TOP));
            _trimmedArt = GraphicsImage::Create(std::move(image));
        }
    }
    trimmed = trimmed && _trimmedArt;
    if (_trimmed == trimmed)
        return;
    _trimmed = trimmed;

    _art.setImage(trimmed ? _trimmedArt : ui_character_inventory_background);
    _strip.setVisible(!trimmed);
    setBackground(trimmed ? nullptr : ui_leather_mm7);
    setFixedSize(trimmed ? TRIMMED_SIZE : WHOLE_SIZE);
    _grid.setFixedSize(trimmed ? TRIMMED_SIZE : WHOLE_SIZE);
    _grid.setGridOrigin({6, trimmed ? 9 - TRIMMED_TOP : 9});
}
