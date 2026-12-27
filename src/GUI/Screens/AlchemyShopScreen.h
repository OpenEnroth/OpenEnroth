#pragma once

#include <vector>

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"

#include "MagicAlchemyShopScreen.h"

class AlchemyShopScreen : public MagicAlchemyShopScreen {
 public:
    explicit AlchemyShopScreen(HouseId houseId) : MagicAlchemyShopScreen(houseId) {}
    virtual ~AlchemyShopScreen() {}

 protected:
    virtual void playHouseGoodbyeSpeech() override;

 private:
    virtual void generateShopItems(bool isSpecial) override;
    virtual std::vector<DialogueId> listShopLearnableSkills() override;
    [[nodiscard]] virtual std::vector<DialogueId> listItemServices() const override {
        return {DIALOGUE_SHOP_SELL, DIALOGUE_SHOP_IDENTIFY};
    }
};
