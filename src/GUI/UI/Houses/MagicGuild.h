#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/Houses/ShopShelves.h"
#include "GUI/UI/UIHouses.h"

class GUIWindow_MagicGuild : public GUIWindow_House {
 public:
    explicit GUIWindow_MagicGuild(HouseId houseId);
    virtual ~GUIWindow_MagicGuild() override;

    virtual void updateWidgets() override;
    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const override;
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 protected:
    virtual void buildPage(HousePage *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePage &page) const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseScreenClick() override;

 private:
    /**
     * @offset 0x4BC8D5
     */
    void generateSpellBooksForGuild();

    /**
     * @return                          What the guild says about the books on sale: about the one under the mouse, or
     *                                  when to come back for new ones.
     */
    [[nodiscard]] std::optional<HouseNotice> booksNotice() const;

    /**
     * @return                          Whether the active character is a member of the guild.
     */
    [[nodiscard]] bool isMember() const;

 private:
    ShopShelves _shelves;
};
