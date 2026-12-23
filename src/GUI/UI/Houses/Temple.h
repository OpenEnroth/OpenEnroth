#pragma once

#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "Engine/Objects/Character.h"

class GUIWindow_Temple : public GUIWindow_House {
 public:
    explicit GUIWindow_Temple(HouseId houseId);
    virtual ~GUIWindow_Temple() {}

    virtual void houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void updateDialogueOnEscape() override;
    virtual void playHouseGoodbyeSpeech() override;

 protected:
    [[nodiscard]] virtual bool canPickTopic() const override;
    [[nodiscard]] virtual bool isTopicOffered(DialogueId topic) const override;

    void mainDialogue();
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
