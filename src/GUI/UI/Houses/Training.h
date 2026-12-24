#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

#include "Utility/IndexedArray.h"

class GUIWindow_Training : public GUIWindow_House {
 public:
    explicit GUIWindow_Training(HouseId houseId);
    virtual ~GUIWindow_Training() {}

 protected:
    virtual void buildPage(HousePage *page) override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    [[nodiscard]] virtual bool picksActiveCharacter() const override {
        return true;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;

 private:
    void train();

 private:
    std::vector<int> _charactersTrainedLevels;
};
