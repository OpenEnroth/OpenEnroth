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

#include "GUI/UI/ItemGrid.h"

GUIWindow_Chest::GUIWindow_Chest(int chestId) : GameScreenOverlay(WINDOW_CHEST, CHARACTERS_ACTIVE), _chestId(chestId) {
    view().setBackground(assets->getIcon(chestTable[vChests[chestId].chestTypeId].textureName));
    _items.setId("Chest_Items");
    _items.setMessage(UIMSG_CHEST_ClickItem);
    _items.setSize({460, 343});
    view().addChild(&_items, {-1, 0}); // Vanilla's button starts a unit left of the chest.

    // The panel of the four buttons is at (468, 314) in vanilla coordinates.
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
    GameScreenOverlay::Update();

    if (current_screen_type == SCREEN_CHEST_INVENTORY && pParty->hasActiveCharacter()) {
        draw_leather(frameRect.topLeft());
        CharacterUI_InventoryTab_Draw(&pParty->activeCharacter(), true, frameRect.topLeft());
    } else if (current_screen_type == SCREEN_CHEST) {
        int chestDescId = vChests[_chestId].chestTypeId;
        Pointi chestOffset = chestTable[chestDescId].inventoryOffset; // In vanilla coordinates.
        Sizei chestSize = chestTable[chestDescId].size;

        render->SetUIClipRect(Recti(frameRect.topLeft() + chestOffset, Sizei(32 * chestSize.w, 32 * chestSize.h)));
        CharacterUI_DrawPickedItemUnderlay(chestOffset, frameRect.topLeft());
        render->ResetUIClipRect();

        for (InventoryEntry entry : vChests[_chestId].inventory.entries()) {
            if (entry.zone() != INVENTORY_ZONE_GRID)
                continue;

            std::shared_ptr<GraphicsImage> item_texture = assets->getIcon(entry->GetIconName());
            int X_offset = itemOffset(item_texture->width());
            int Y_offset = itemOffset(item_texture->height());
            int itemPixelPosX = chestOffset.x + 32 * entry.geometry().x + X_offset;
            int itemPixelPosY = chestOffset.y + 32 * entry.geometry().y + Y_offset;
            assert(0 < itemPixelPosX && itemPixelPosX < 640);
            assert(0 < itemPixelPosY && itemPixelPosY < 480);
            render->DrawQuad2D(item_texture, frameRect.topLeft() + Pointi(itemPixelPosX, itemPixelPosY));
        }
    }
}
