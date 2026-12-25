#include "ItemGrid.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include "Engine/Objects/Item.h"
#include "Engine/AssetsManager.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h" // Add this include at the top of the file
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/mm7_data.h"

#include "Library/Color/ColorTable.h"

static int roundIntDown(int a, int b) {
    return a - a % b;
}

static int divIntDown(int a, int b) {
    return a >= 0 ? a / b : -1 - (-1 - a) / b;
}

int itemOffset(int dimension) {
    if (dimension < 14)
        dimension = 14;

    int offset = (roundIntDown(dimension - 14, 32) + 32 - dimension) / 2;

    assert(-9 <= offset && offset <= 9);
    return offset;
}

Pointi mapToInventoryGrid(Pointi mousePos, Pointi inventoryTopLeft, Item* heldItem) {
    // check if heldItem is null

    if (heldItem && heldItem->itemId != ITEM_NULL) {
        // If holding an item, we want to snap to the center of the grid cell rather than the edge
        mousePos += Pointi(16, 16);
        // We need to calulate the image width and height and then define the item offset from that
        std::shared_ptr<GraphicsImage> pTexture = assets->getIcon(heldItem->GetIconName());
        signed int X_offset = itemOffset(pTexture->width());
        signed int Y_offset = itemOffset(pTexture->height());
        mousePos -= Pointi(X_offset, Y_offset);
    }
    Pointi relativePos = mousePos - inventoryTopLeft;
    return Pointi(divIntDown(relativePos.x, 32), divIntDown(relativePos.y, 32));
}

Pointi mapFromInventoryGrid(Pointi gridPos, Pointi inventoryTopLeft) {
    return gridPos * 32 + inventoryTopLeft;
}

void drawInventoryItem(Pointi pos, Item *item, Ptr<GraphicsImage> texture, bool markUnidentified) {
    if (item->ItemEnchanted()) { // enchant animation
        std::shared_ptr<GraphicsImage> enchantment_texture;
        if (item->AuraEffectRed()) {
            enchantment_texture = assets->getIcon("sptext01");
        } else if (item->AuraEffectBlue()) {
            enchantment_texture = assets->getIcon("sp28a");
        } else if (item->AuraEffectGreen()) {
            enchantment_texture = assets->getIcon("sp30a");
        } else if (item->AuraEffectPurple()) {
            enchantment_texture = assets->getIcon("sp91a");
        } else {
            assert(false);
        }

        // TODO(pskelton): #time check tickcount usage here
        render->BlendTextures(pos.x, pos.y, texture, enchantment_texture, platform->tickCount() / 10, 0, 255);
    } else if (item->IsBroken()) {
        render->DrawQuad2D(texture, pos, colorTable.Red);
    } else if (!item->IsIdentified() && markUnidentified) {
        render->DrawQuad2D(texture, pos, colorTable.Green);
    } else {
        render->DrawQuad2D(texture, pos);
    }
}

void startEnchantmentAnimation(Item *item, ItemFlag aura) {
    item->ResetEnchantAnimation();
    item->flags |= aura;
    ItemEnchantmentTimer = Duration::fromRealtimeSeconds(2);
}

void updateEnchantmentAnimation(Duration dt) {
    if (ItemEnchantmentTimer) {
        ItemEnchantmentTimer = std::max(0_ticks, ItemEnchantmentTimer - dt);
        return;
    }

    for (Character &character : pParty->pCharacters) {
        for (InventoryEntry entry : character.inventory.entries()) {
            if (!entry->ItemEnchanted())
                continue;
            entry->ResetEnchantAnimation(); // TODO(captainurist): doesn't belong in Item.
            ptr_50C9A4_ItemToEnchant = nullptr;
        }
    }
}
