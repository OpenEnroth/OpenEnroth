#pragma once

#include <optional>
#include <string>

#include "Engine/Data/HouseEnums.h"

#include "GUI/GUIDialogues.h"
#include "GUI/Widgets/ShopShelvesWidget.h"

#include "HouseScreen.h"

class MagicGuildScreen : public HouseScreen {
 public:
    explicit MagicGuildScreen(HouseId houseId);
    virtual ~MagicGuildScreen() override;

    virtual void updateWidgets() override;
    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const override;

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId topic) override;

 private:
    /**
     * Sells the active character a book of the guild.
     *
     * @param slot                      Slot of the book on the shelves.
     */
    void buyBook(int slot);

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
    ShopShelvesWidget _shelves;
};
