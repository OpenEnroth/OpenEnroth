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
#include "Engine/Engine.h"

#include "GUI/UI/UICharacter.h"

#include "Io/KeyboardInputHandler.h"

static void closeChest() {
    pGUIWindow_CurrentChest = nullptr;
    current_screen_type = SCREEN_GAME;
    gameTimer->setPaused(false);
}

GUIWindow_Chest::GUIWindow_Chest(int chestId) :
    GameScreenOverlay(WINDOW_CHEST), _chestId(chestId), _inventory("Chest_Inventory") {
    _chestArt = assets->getIcon(chestTable[vChests[chestId].chestTypeId].textureName);
    view()->setBackground(_chestArt);
    viewPanel()->setFrameStyle(VIEW_FRAME_STONE);
    viewPanel()->setHidesWorld(true);
    viewPanel()->setBackdrop(_chestArt);
    _items.setId("Chest_Items");
    _items.setFixedSize(VIEW_OPENING_SIZE);
    _items.setInventory(&vChests[chestId].inventory);
    _items.setGridOrigin(chestTable[vChests[chestId].chestTypeId].inventoryOffset - LEGACY_VIEWPORT.topLeft());
    view()->addChild(&_items, {0, 0});
    _inventory.setVisible(false);
    view()->addChild(&_inventory, {0, 0});

    _exit.setId("Chest_Exit");
    _exit.clicked().connect(this, &GUIWindow_Chest::escape);
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setImage(ui_exit_cancel_button_background);
    lower()->addChild(&_exit, {3, 131});
    _items.clicked().connect(this, [this] { Chest::OnChestLeftClick(_items.mousePoint()); });
    _inventory.grid()->clicked().connect(this, [this] {
        pParty->activeCharacter().OnInventoryLeftClick(_inventory.grid()->mousePoint());
    });

    _take.setActions({INPUT_ACTION_INTERACT});
    _take.setRepeat(true);
    _take.activated().connect(this, [] { Chest::GrabItem(keyboardInputHandler->IsTakeAllToggled()); });

    current_screen_type = SCREEN_CHEST;
    gameTimer->setPaused(true);
    updateWidgets();
}

GUIWindow_Chest::~GUIWindow_Chest() = default;

void GUIWindow_Chest::escape() {
    back_to_game();
    PlayButtonClickSound();
    if (current_screen_type == SCREEN_CHEST_INVENTORY) {
        current_screen_type = SCREEN_CHEST;
    } else {
        closeChest();
    }
}

void GUIWindow_Chest::updateWidgets() {
    bool inventory = current_screen_type == SCREEN_CHEST_INVENTORY && pParty->hasActiveCharacter();
    _items.setVisible(!inventory);
    _inventory.setVisible(inventory);
    if (inventory)
        _inventory.setInventory(&pParty->activeCharacter().inventory);
    view()->setBackground(inventory ? nullptr : _chestArt);
}

void GUIWindow_Chest::fitView(Sizei viewSize) {
    if (!_inventory.isVisible())
        return;
    _inventory.setTrimmed(viewFrameFits(viewPanel()->frameStyle(), InventoryView::TRIMMED_SIZE, viewSize));
    view()->setFixedSize(_inventory.artSize());
}
