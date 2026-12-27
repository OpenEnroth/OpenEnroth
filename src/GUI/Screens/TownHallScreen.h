#pragma once

#include <optional>
#include <string>

#include "Engine/GUIDialogues.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Data/HouseEnums.h"

#include "HouseScreen.h"

class TownHallScreen : public HouseScreen {
 public:
    explicit TownHallScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~TownHallScreen() {}

    /**
     * @return                          Text to show after the player has clicked on the "Bounty Hunt" topic.
     */
    [[nodiscard]] std::string bountyHuntingText() const;

    static MonsterId randomMonsterForHunting(HouseId townhall);

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override {
        return std::nullopt;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult proprietorTopicSelected(DialogueId topic) override;
    [[nodiscard]] virtual std::string spokenText() const override;

 private:
    void payFine(int amount);

    /**
     * Handler for the "Bounty Hunt" topic of a town hall.
     *
     * Regenerates bounty if needed, gives gold for a completed bounty hunt, and updates the current reply message to
     * be retrieved later with a call to `bountyHuntingText`.
     */
    void bountyHuntingTopicSelected();

    std::string _bountyHuntText = "";
    MonsterId _bountyHuntMonsterId = MONSTER_INVALID;
};
