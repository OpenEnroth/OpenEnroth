#include "MagicAlchemyShopScreen.h"

#include <algorithm>

Pointi MagicAlchemyShopScreen::shelfPosition(int slot, Sizei size) const {
    Pointi result;
    if (slot >= 6) {
        result = {75 * slot - size.w / 2 + 40 - 450, std::max(0, 308 - size.h)};
    } else {
        result = {75 * slot - size.w / 2 + 40, std::max(0, 152 - size.h)};
    }
    if ((slot == 0 || slot == 6) && result.x < 18)
        result.x = 18;
    if ((slot == 5 || slot == 11) && result.x > 457 - size.w)
        result.x = 457 - size.w;
    return result;
}
