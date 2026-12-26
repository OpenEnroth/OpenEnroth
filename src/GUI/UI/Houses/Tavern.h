#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/GUIDialogues.h"

class TavernScreen : public HouseScreen {
 public:
    explicit TavernScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~TavernScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    [[nodiscard]] virtual std::string spokenText() const override;
    [[nodiscard]] virtual bool picksActiveCharacter() const override {
        return true;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;

 private:
    /**
     * Rents a room, which leads to the rest screen, if the party can pay.
     *
     * @return                          What the topic did.
     */
    TopicResult payForRoom();
    void buyFood();
};
