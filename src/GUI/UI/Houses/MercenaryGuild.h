#pragma once

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

void MercenaryGuildDialog();

class GUIWindow_MercenaryGuild : public GUIWindow_House {
 public:
    explicit GUIWindow_MercenaryGuild(HouseId houseId) : GUIWindow_House(houseId) {}
    virtual ~GUIWindow_MercenaryGuild() {}

    /**
     * @offset 0x4B6478
     *
     * @brief Mercenary guild in MM6.
     */
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;

 protected:
    [[nodiscard]] virtual bool showsProprietorTopics() const override;

 private:
    /**
     * @return                          Whether the active character is a member of the guild.
     */
    [[nodiscard]] bool isMember() const;
};
