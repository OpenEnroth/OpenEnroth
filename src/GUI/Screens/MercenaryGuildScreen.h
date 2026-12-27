#pragma once

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"

#include "HouseScreen.h"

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
    virtual TopicResult proprietorTopicSelected(DialogueId topic) override;

 private:
    /**
     * @return                          Whether the active character is a member of the guild.
     */
    [[nodiscard]] bool isMember() const;
};
