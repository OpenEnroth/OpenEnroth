#pragma once

#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/GUIDialogues.h"

class MercenaryGuildScreen : public HouseScreen {
 public:
    explicit MercenaryGuildScreen(HouseId houseId) : HouseScreen(houseId) {}
    virtual ~MercenaryGuildScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;

    /**
     * @offset 0x4B6478
     *
     * @brief Mercenary guild in MM6.
     */
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;

 private:
    /**
     * @return                          Whether the active character is a member of the guild.
     */
    [[nodiscard]] bool isMember() const;
};
