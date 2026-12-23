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

    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void playHouseGoodbyeSpeech() override;

    /**
     * Moves the amount of gold that the player confirmed, and goes back to the topics.
     *
     * @param result                    Whether the player confirmed the text or cancelled it.
     */
    virtual void textInputFinishedEvent(TextInputResult result) override;

 protected:
    [[nodiscard]] virtual bool showsProprietorTopics() const override {
        return true;
    }
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;

    void mainDialogue();
    void amountDialogue();
    void deposit(int amount);
    void withdraw(int amount);
};
