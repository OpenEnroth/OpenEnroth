#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

class GUIWindow_Bank : public GUIWindow_House {
 public:
    explicit GUIWindow_Bank(HouseId houseId) : GUIWindow_House(houseId) {}
    virtual ~GUIWindow_Bank() {}

 protected:
    virtual void buildPage(HousePage *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePage &page) const override {
        return std::nullopt;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual void amountEntered(int amount) override;
    virtual void playHouseGoodbyeSpeech() override;

 private:
    void deposit(int amount);
    void withdraw(int amount);
};
