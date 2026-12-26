#pragma once

#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/GUIDialogues.h"

#include "MagicAlchemyShopScreen.h"

class MagicShopScreen : public MagicAlchemyShopScreen {
 public:
    explicit MagicShopScreen(HouseId houseId) : MagicAlchemyShopScreen(houseId) {}
    virtual ~MagicShopScreen() {}

 private:
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};
