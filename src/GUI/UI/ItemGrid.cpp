#include "ItemGrid.h"

#include <cassert>
#include <algorithm>
#include <memory>

#include "Engine/Objects/Item.h"
#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/mm7_data.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Party.h"

#include "GUI/GUIWindow.h"

#include "Library/Platform/Interface/Platform.h"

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

void drawInventoryItem(const ArtScale &art, Item *item, Ptr<GraphicsImage> texture, bool markUnidentified) {
    Recti rect = art.rect(Pointi(), texture->size());
    if (item->ItemEnchanted()) {
        std::shared_ptr<GraphicsImage> enchantment;
        if (item->AuraEffectRed()) {
            enchantment = assets->getIcon("sptext01");
        } else if (item->AuraEffectBlue()) {
            enchantment = assets->getIcon("sp28a");
        } else if (item->AuraEffectGreen()) {
            enchantment = assets->getIcon("sp30a");
        } else if (item->AuraEffectPurple()) {
            enchantment = assets->getIcon("sp91a");
        } else {
            assert(false);
        }

        // TODO(pskelton): #time check tickcount usage here
        render->BlendTextures(rect, texture, enchantment, platform->tickCount() / 10, 0, 255);
    } else if (item->IsBroken()) {
        render->DrawQuad2D(texture, rect, colorTable.Red);
    } else if (!item->IsIdentified() && markUnidentified) {
        render->DrawQuad2D(texture, rect, colorTable.Green);
    } else {
        render->DrawQuad2D(texture, rect);
    }
}

void startEnchantmentAnimation(Item *item, ItemFlag aura) {
    item->ResetEnchantAnimation();
    item->flags |= aura;
    ItemEnchantmentTimer = Duration::fromRealtimeSeconds(2);
}

static bool isItemScreenOpen() {
    switch (currentScreenType()) {
    case SCREEN_CHARACTERS:
    case SCREEN_CASTING:
    case SCREEN_CHEST_INVENTORY:
    case SCREEN_SHOP_INVENTORY:
    case SCREEN_HOUSE: // Shops show the inventory to sell, identify and repair.
        return true;
    default:
        return false;
    }
}

static bool isEnchantmentAnimationShown() {
    if (!isItemScreenOpen() || !pParty->hasActiveCharacter())
        return false;
    return std::ranges::any_of(pParty->activeCharacter().inventory.entries(), [](InventoryEntry entry) { return entry->ItemEnchanted(); });
}

void passEnchantmentAnimationTime(Duration dt) {
    if (isEnchantmentAnimationShown())
        ItemEnchantmentTimer = std::max(0_ticks, ItemEnchantmentTimer - dt);
}

void endEnchantmentAnimation() {
    if (ItemEnchantmentTimer || !isEnchantmentAnimationShown())
        return;
    for (InventoryEntry entry : pParty->activeCharacter().inventory.entries())
        entry->ResetEnchantAnimation(); // TODO(captainurist): doesn't belong in Item.
    ptr_50C9A4_ItemToEnchant = nullptr;
}
