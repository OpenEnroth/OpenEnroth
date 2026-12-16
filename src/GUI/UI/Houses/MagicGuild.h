#pragma once

#include <vector>

#include "GUI/UI/Houses/ShopShelves.h"
#include "GUI/UI/UIHouses.h"

class GUIWindow_MagicGuild : public GUIWindow_House {
 public:
    explicit GUIWindow_MagicGuild(HouseId houseId);
    virtual ~GUIWindow_MagicGuild() override;

    virtual void houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void houseScreenClick() override;
    virtual void showItemPopup() override;

 protected:
    virtual void hideSceneContent() override;

    /**
     * @param point                     Point in units.
     * @return                          Slot of the spellbook on the shelves at the point, or -1 when none is there.
     */
    [[nodiscard]] int shelfItemAt(Pointi point) const;

    /**
     * @offset 0x4BC8D5
     */
    void generateSpellBooksForGuild();

    void mainDialogue();
    void buyBooksDialogue();

 private:
    ShopShelves _shelves;
};
