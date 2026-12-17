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

GUIWindow_Chest::GUIWindow_Chest(int chestId) : GameScreenOverlay(WINDOW_CHEST, CHARACTERS_ACTIVE), _chestId(chestId) {
    _chestArt = assets->getIcon(chestTable[vChests[chestId].chestTypeId].textureName);
    view().setBackground(_chestArt);
    setFramesView(true);
    _inventoryArt.setImage(ui_character_inventory_background);
    view().addChild(&_inventoryArt, {0, 0});
    _strip.setImage(assets->getIcon("fr_strip"));
    view().addChild(&_strip, {0, 297});
    _items.setId("Chest_Items");
    _items.setMessage(UIMSG_CHEST_ClickItem);
    _items.setSize({460, 344});
    view().addChild(&_items, {0, 0});

    _exit.setId("Chest_Exit");
    _exit.setMessage(UIMSG_Escape);
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setImage(ui_exit_cancel_button_background);
    lower().addChild(&_exit, {3, 131});
    addWidgetButton(&_items);
    addWidgetButton(&_exit);

    current_screen_type = SCREEN_CHEST;
    gameTimer->setPaused(true);
}

GUIWindow_Chest::~GUIWindow_Chest() = default;

void GUIWindow_Chest::Update() {
    // The active character's inventory can take the chest's place, over the leather, with a strip over the row of tabs
    // the inventory art has.
    bool inventory = current_screen_type == SCREEN_CHEST_INVENTORY && pParty->hasActiveCharacter();
    view().setBackground(inventory ? ui_leather_mm7 : _chestArt);
    _inventoryArt.setVisible(inventory);
    _strip.setVisible(inventory);
    if (inventory) {
        _items.setInventory(&pParty->activeCharacter().inventory);
        _items.setGridOrigin({6, 9});
        _items.setLook(INVENTORY_GRID_ALL_MARKED);
    } else {
        _items.setInventory(&vChests[_chestId].inventory);
        _items.setGridOrigin(chestTable[vChests[_chestId].chestTypeId].inventoryOffset - LEGACY_VIEWPORT.topLeft());
        _items.setLook(INVENTORY_GRID_PLAIN);
    }

    GameScreenOverlay::Update();
}
