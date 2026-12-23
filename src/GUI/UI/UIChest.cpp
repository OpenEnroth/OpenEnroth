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

#include "Io/AutoRepeat.h"
#include "Io/KeyboardInputHandler.h"

#include "Library/Signals/DeferredCalls.h"

static void closeChest() {
    pGUIWindow_CurrentChest = nullptr;
    current_screen_type = SCREEN_GAME;
    gameTimer->setPaused(false);
}

GUIWindow_Chest::GUIWindow_Chest(int chestId) :
    GameScreenOverlay(WINDOW_CHEST, CHARACTERS_ACTIVE), _chestId(chestId), _inventory("Chest_Inventory") {
    _chestArt = assets->getIcon(chestTable[vChests[chestId].chestTypeId].textureName);
    view().setBackground(_chestArt);
    setViewFrameStyle(VIEW_FRAME_STONE);
    setHidesWorld(true);
    _items.setId("Chest_Items");
    _items.box().setFixedSize(VIEW_OPENING_SIZE);
    _items.setInventory(&vChests[chestId].inventory);
    _items.setGridOrigin(chestTable[vChests[chestId].chestTypeId].inventoryOffset - LEGACY_VIEWPORT.topLeft());
    view().addChild(&_items, {0, 0});
    _inventory.setVisible(false);
    view().addChild(&_inventory, {0, 0});

    _exit.setId("Chest_Exit");
    _exit.clicked().connect(this, [this] { escape(); });
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setImage(ui_exit_cancel_button_background);
    lower().addChild(&_exit, {3, 131});
    _items.clicked().connect(this, [this] { Chest::OnChestLeftClick(_items.mousePoint()); });
    _inventory.grid().clicked().connect(this, [this] {
        pParty->activeCharacter().OnInventoryLeftClick(_inventory.grid().mousePoint());
    });

    _take.setActions({INPUT_ACTION_INTERACT});
    _take.setAutoRepeat(false);
    _take.activated().connect(this, [this] {
        takeItem();
        _takeRepeat.start(AUTO_REPEAT_DELAY, AUTO_REPEAT_INTERVAL);
    });
    _takeRepeat.timeout().connect(this, [this] {
        if (_take.isEnabled() && keyboardInputHandler->isHeld(INPUT_ACTION_INTERACT))
            takeItem();
    });
    _takeRepeat.start(AUTO_REPEAT_DELAY, AUTO_REPEAT_INTERVAL); // The key can be held since it opened the chest.

    current_screen_type = SCREEN_CHEST;
    gameTimer->setPaused(true);
}

GUIWindow_Chest::~GUIWindow_Chest() = default;

void GUIWindow_Chest::escape() {
    back_to_game();
    deferredCalls().clearInput();
    PlayButtonClickSound();
    if (current_screen_type == SCREEN_CHEST_INVENTORY) {
        current_screen_type = SCREEN_CHEST;
    } else {
        closeChest(); // Destroys this window.
    }
}

void GUIWindow_Chest::updateWidgets() {
    bool inventory = current_screen_type == SCREEN_CHEST_INVENTORY && pParty->hasActiveCharacter();
    _items.setVisible(!inventory);
    _inventory.setVisible(inventory);
    if (inventory)
        _inventory.setInventory(&pParty->activeCharacter().inventory);
    view().setBackground(inventory ? nullptr : _chestArt);
}

void GUIWindow_Chest::fitView(Sizei viewSize) {
    if (!_inventory.isVisible())
        return;
    _inventory.setTrimmed(viewFrameFits(viewFrameStyle(), InventoryView::TRIMMED_SIZE, viewSize));
    view().setSize(_inventory.layoutBox().minSize());
}

void GUIWindow_Chest::takeItem() {
    defer([] {
        deferredCalls().clearInput();
        Chest::GrabItem(keyboardInputHandler->IsTakeAllToggled());
    }, DEFERRED_CALL_INPUT);
}
