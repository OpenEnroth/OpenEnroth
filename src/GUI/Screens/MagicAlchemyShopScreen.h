#pragma once

#include "Engine/Data/HouseEnums.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"

#include "ShopScreen.h"

class MagicAlchemyShopScreen : public ShopScreen {
 public:
    explicit MagicAlchemyShopScreen(HouseId houseId) : ShopScreen(houseId) {}
    virtual ~MagicAlchemyShopScreen() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot, Sizei size) const override;
};
