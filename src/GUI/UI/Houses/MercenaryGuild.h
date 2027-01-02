#pragma once

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

void MercenaryGuildDialog();

class GUIWindow_MercenaryGuild : public GUIWindow_House {
 public:
    explicit GUIWindow_MercenaryGuild(HouseId houseId) : GUIWindow_House(houseId) {}
    virtual ~GUIWindow_MercenaryGuild() {}

    virtual void houseDialogueOptionSelected(DialogueId option) override;

    /**
     * @brief Mercenary guild in MM6.
     *
     * @offset 0x4B6478
     */
    virtual void houseSpecificDialogue() override;
};
