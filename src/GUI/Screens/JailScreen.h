#pragma once

#include "Engine/Data/HouseEnums.h"

#include "HouseScreen.h"

class JailScreen : public HouseScreen {
 public:
    explicit JailScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~JailScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
};
