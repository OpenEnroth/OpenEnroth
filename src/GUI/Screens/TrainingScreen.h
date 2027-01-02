#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Engine/GUIDialogues.h"
#include "Engine/Data/HouseEnums.h"

#include "HouseScreen.h"

class TrainingScreen : public HouseScreen {
 public:
    explicit TrainingScreen(HouseId houseId);
    virtual ~TrainingScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    virtual TopicResult proprietorTopicSelected(DialogueId topic) override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;

 private:
    void train();

 private:
    std::vector<int> _charactersTrainedLevels;
};
