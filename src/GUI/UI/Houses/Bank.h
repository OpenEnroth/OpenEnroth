#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/GUIDialogues.h"

class BankScreen : public HouseScreen {
 public:
    explicit BankScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~BankScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override {
        return std::nullopt;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual void amountEntered(int amount) override;
    virtual void playHouseGoodbyeSpeech() override;

 private:
    void deposit(int amount);
    void withdraw(int amount);
};
