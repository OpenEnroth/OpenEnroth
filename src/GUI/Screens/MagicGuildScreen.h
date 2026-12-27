#pragma once

#include <optional>
#include <string>

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"

#include "GUI/Widgets/PopupSource.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"

#include "WaresScreen.h"

class MagicGuildScreen : public WaresScreen {
 public:
    explicit MagicGuildScreen(HouseId houseId);
    virtual ~MagicGuildScreen() override;

    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const override;

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    [[nodiscard]] virtual bool isWaresTopic(DialogueId topic) const override;
    [[nodiscard]] virtual Item *ware(int slot) const override;

 private:
    [[nodiscard]] virtual Pointi shelfPosition(int slot, Sizei size) const override;
    [[nodiscard]] virtual std::optional<PopupSubject> warePopup(Item *item) const override;
    [[nodiscard]] virtual std::string warePhrase(Item *item) const override;
    [[nodiscard]] virtual Time &restockTime() const override;

    /**
     * @offset 0x4BC8D5
     */
    virtual void restock() override;

    /**
     * @return                          Whether the active character is a member of the guild.
     */
    [[nodiscard]] bool isMember() const;
};
