#include "UIChest.h"

#include <memory>

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Timer.h"
#include "Engine/Party.h"
#include "Engine/AssetsManager.h"
#include "Engine/Tables/ChestTable.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/UI/UICharacter.h"

GUIWindow_Chest::GUIWindow_Chest(int chestId) :
    GameScreenOverlay(WINDOW_CHEST, CHARACTERS_ACTIVE), _chestId(chestId), _inventory("Chest_Inventory") {
    _chestArt = assets->getIcon(chestTable[vChests[chestId].chestTypeId].textureName);
    view().setBackground(_chestArt);
    setViewFrameStyle(VIEW_FRAME_STONE);
    setHidesWorld(true);
    _items.setId("Chest_Items");
    _items.setSize(VIEW_OPENING_SIZE);
    _items.setInventory(&vChests[chestId].inventory);
    _items.setGridOrigin(chestTable[vChests[chestId].chestTypeId].inventoryOffset - LEGACY_VIEWPORT.topLeft());
    view().addChild(&_items, {0, 0});
    _inventory.setVisible(false);
    view().addChild(&_inventory, {0, 0});

    _exit.setId("Chest_Exit");
    _exit.setMessage(UIMSG_Escape);
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setImage(ui_exit_cancel_button_background);
    lower().addChild(&_exit, {3, 131});
    addWidgetButton(&_items);
    addWidgetButton(&_inventory.grid());
    addWidgetButton(&_exit);
    for (InventoryGrid *grid : {&_items, &_inventory.grid()})
        grid->clicked().connect(this, [this] { gridClicked(); });

    current_screen_type = SCREEN_CHEST;
    gameTimer->setPaused(true);
}

GUIWindow_Chest::~GUIWindow_Chest() = default;

void GUIWindow_Chest::fitView(Sizei viewSize) {
    bool inventory = current_screen_type == SCREEN_CHEST_INVENTORY && pParty->hasActiveCharacter();
    _items.setVisible(!inventory);
    _inventory.setVisible(inventory);
    if (inventory)
        _inventory.setInventory(&pParty->activeCharacter().inventory);

    _inventory.setTrimmed(inventory && viewFrameFits(viewFrameStyle(), InventoryView::TRIMMED_SIZE, viewSize));
    if (inventory) {
        view().setBackground(nullptr);
        view().setSize(_inventory.layoutBox().minSize());
    } else {
        view().setBackground(_chestArt);
    }
}

void GUIWindow_Chest::gridClicked() {
    if (current_screen_type == SCREEN_CHEST_INVENTORY) {
        pParty->activeCharacter().OnInventoryLeftClick(inventoryGrid().mousePoint());
        return;
    }
    Chest::OnChestLeftClick(inventoryGrid().mousePoint());
}
