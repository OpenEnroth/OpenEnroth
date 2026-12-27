#pragma once

#include <array>
#include <vector>

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"

#include "ShopScreen.h"

class WeaponShopScreen : public ShopScreen {
 public:
    explicit WeaponShopScreen(HouseId houseId) : ShopScreen(houseId) {}
    virtual ~WeaponShopScreen() {}

 protected:
    virtual TopicResult proprietorTopicSelected(DialogueId topic) override;

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot, Sizei size) const override;
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;

 private:
    std::array<int, 6> _itemY = {}; // How low each item hangs on the wall.
};
