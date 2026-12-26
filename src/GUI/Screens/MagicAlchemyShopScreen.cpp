#include "MagicAlchemyShopScreen.h"

#include <algorithm>
#include <array>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/ItemGrid.h"

#include "Io/Mouse.h"

#include "CharacterScreen.h"
#include "GameScreen.h"
#include "ShopScreen.h"

Pointi MagicAlchemyShopScreen::shelfPosition(int slot) const {
    GraphicsImage &image = *shop_ui_items_in_store[slot];
    Pointi result;
    if (slot >= 6) {
        result = {75 * slot - image.width() / 2 + 40 - 450, std::max(0, 308 - image.height())};
    } else {
        result = {75 * slot - image.width() / 2 + 40, std::max(0, 152 - image.height())};
    }
    if ((slot == 0 || slot == 6) && result.x < 18)
        result.x = 18;
    if ((slot == 5 || slot == 11) && result.x > 457 - image.width())
        result.x = 457 - image.width();
    return result;
}
