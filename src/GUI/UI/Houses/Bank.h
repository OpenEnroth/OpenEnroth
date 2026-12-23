#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

class GUIWindow_Bank : public GUIWindow_House {
 public:
    explicit GUIWindow_Bank(HouseId houseId) : GUIWindow_House(houseId) {}
    virtual ~GUIWindow_Bank() {}

    virtual void houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void playHouseGoodbyeSpeech() override;

 protected:
    [[nodiscard]] virtual bool showsProprietorTopics() const override {
        return true;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;

    void mainDialogue();
    void putGoldDialogue();
    void getGoldDialogue();
};
