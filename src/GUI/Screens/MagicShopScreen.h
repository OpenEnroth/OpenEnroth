#pragma once

#include <vector>

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"

#include "MagicAlchemyShopScreen.h"

class MagicShopScreen : public MagicAlchemyShopScreen {
 public:
    explicit MagicShopScreen(HouseId houseId) : MagicAlchemyShopScreen(houseId) {}
    virtual ~MagicShopScreen() {}

 private:
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
};
