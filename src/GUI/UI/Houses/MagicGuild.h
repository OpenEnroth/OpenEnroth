#pragma once

#include <vector>

#include "GUI/UI/Houses/ShopWidgets.h"
#include "GUI/UI/UIHouses.h"

class GUIWindow_MagicGuild : public GUIWindow_House {
 public:
    explicit GUIWindow_MagicGuild(HouseId houseId);
    virtual ~GUIWindow_MagicGuild() override;

    virtual void houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void houseScreenClick() override;
    [[nodiscard]] virtual int shelfItemAt(Pointi point) const override;

 protected:
    virtual void hideSceneContent() override;

    /**
     * @offset 0x4BC8D5
     */
    void generateSpellBooksForGuild();

    void mainDialogue();
    void buyBooksDialogue();

 private:
    ShopShelves _shelves;
};
