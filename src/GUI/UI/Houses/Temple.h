#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "Engine/Objects/Character.h"

class GUIWindow_Temple : public GUIWindow_House {
 public:
    explicit GUIWindow_Temple(HouseId houseId);
    virtual ~GUIWindow_Temple() {}

 protected:
    virtual void buildPage(HousePage *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePage &page) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void playHouseGoodbyeSpeech() override;
    [[nodiscard]] virtual bool picksActiveCharacter() const override {
        return true;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;

 private:
    void heal();
    void donate();

    /**
     * @offset 0x4B6FF9
     */
    bool isPlayerHealableByTemple(const Character &player) const;

    /**
     * @return                          Whether this is one of the three temples that raise the dead as zombies.
     */
    bool isEvilTemple() const;

 private:
    std::vector<int> _templeSpellCounter;
};
