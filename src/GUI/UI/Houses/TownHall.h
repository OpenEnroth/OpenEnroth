#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/GUIDialogues.h"

class TownHallScreen : public HouseScreen {
 public:
    explicit TownHallScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~TownHallScreen() {}

    /**
     * @return   Text to show after the player has clicked on the "Bounty Hunt" dialogue option.
     */
    [[nodiscard]] std::string bountyHuntingText() const;

    static MonsterId randomMonsterForHunting(HouseId townhall);

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override {
        return std::nullopt;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    [[nodiscard]] virtual std::string spokenText() const override;
    virtual void amountEntered(int amount) override;

 private:
    void payFine(int amount);

    /**
     * Handler for the "Bounty Hunt" dialogue option in a town hall.
     *
     * Regenerates bounty if needed, gives gold for a completed bounty hunt, and updates the current reply message to
     * be retrieved later with a call to `bountyHuntingText`.
     */
    void bountyHuntingDialogueOptionClicked();

    std::string _bountyHuntText = "";
    MonsterId _bountyHuntMonsterId = MONSTER_INVALID;
};
