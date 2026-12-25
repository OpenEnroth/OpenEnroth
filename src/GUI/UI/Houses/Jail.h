#pragma once

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

class JailScreen : public HouseScreen {
 public:
    explicit JailScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~JailScreen() {}

 protected:
    virtual void buildPage(HousePage *page) override;
};
