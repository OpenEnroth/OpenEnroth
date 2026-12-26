#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/GUIDialogues.h"

#include "Utility/IndexedArray.h"

class TrainingScreen : public HouseScreen {
 public:
    explicit TrainingScreen(HouseId houseId);
    virtual ~TrainingScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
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
