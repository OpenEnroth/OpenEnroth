#pragma once

#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/GUIDialogues.h"

#include "Library/Geometry/Point.h"

#include "ShopScreen.h"

class ArmorShopScreen : public ShopScreen {
 public:
    explicit ArmorShopScreen(HouseId houseId) : ShopScreen(houseId) {}
    virtual ~ArmorShopScreen() {}

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot) const override;
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};
