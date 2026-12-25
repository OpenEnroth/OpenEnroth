#pragma once

#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

#include "Utility/IndexedArray.h"

class GUIWindow_Training : public GUIWindow_House {
 public:
    explicit GUIWindow_Training(HouseId houseId);
    virtual ~GUIWindow_Training() {}

    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;

 protected:
    void mainDialogue();
    void train();

 private:
    std::vector<int> _charactersTrainedLevels;
};
