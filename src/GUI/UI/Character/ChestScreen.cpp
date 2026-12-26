#include "ChestScreen.h"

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

#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/GameScreen.h"

#include "Io/KeyboardInputHandler.h"

static void closeChest() {
    pGUIWindow_CurrentChest = nullptr;
    gameTimer->setPaused(false);
}

ChestScreen::ChestScreen(int chestId) :
    _chestId(chestId), _inventory("Chest_Inventory") {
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
    _exit.clicked().connect(this, &ChestScreen::escape);
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setImage(ui_exit_cancel_button_background);
    _lower.addChild(&_exit, {3, 131});
    setLowerPanel(&_lower);
    _items.clicked().connect(this, [this] { Chest::OnChestLeftClick(_items.mousePoint()); });
    _inventory.grid()->clicked().connect(this, [this] {
        if (pParty->hasActiveCharacter())
            pParty->activeCharacter().OnInventoryLeftClick(_inventory.grid()->mousePoint());
    });

    _take.setActions({INPUT_ACTION_INTERACT});
    _take.setRepeat(true);
    _take.activated().connect(this, [] { Chest::GrabItem(keyboardInputHandler->IsTakeAllToggled()); });

    setScreenType(SCREEN_CHEST);
    gameTimer->setPaused(true);
    updateWidgets();
}

ChestScreen::~ChestScreen() = default;

void ChestScreen::showInventory() {
    setScreenType(SCREEN_CHEST_INVENTORY);
}

void ChestScreen::escape() {
    PlayButtonClickSound();
    if (screenType() == SCREEN_CHEST_INVENTORY) {
        setScreenType(SCREEN_CHEST);
    } else {
        closeChest();
    }
}

void ChestScreen::updateWidgets() {
    bool inventory = screenType() == SCREEN_CHEST_INVENTORY && pParty->hasActiveCharacter();
    _items.setVisible(!inventory);
    _inventory.setVisible(inventory);
    if (inventory) {
        _inventory.setInventory(&pParty->activeCharacter().inventory);
        _inventory.setTrimmed(viewFrameFits(viewPanel()->frameStyle(), InventoryWidget::TRIMMED_SIZE, gameScreen()->viewSlot()));
    }
    view()->setBackground(inventory ? nullptr : _chestArt);
    view()->setFixedSize(inventory ? _inventory.artSize() : _chestArt->size());
}
