#pragma once

#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

class JailScreen : public HouseScreen {
 public:
    explicit JailScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~JailScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
};
