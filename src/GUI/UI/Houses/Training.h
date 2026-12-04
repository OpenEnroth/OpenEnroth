#pragma once

#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"

#include "Utility/IndexedArray.h"

/**
 * Level cap of a training hall, the highest level its trainer will train a member to.
 *
 * @param hall                          Training hall house id.
 * @return                              Highest trainable level.
 */
int trainingHallMaxLevel(HouseId hall);

class GUIWindow_Training : public GUIWindow_House {
 public:
    explicit GUIWindow_Training(HouseId houseId);
    virtual ~GUIWindow_Training() {}

    virtual void houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void updateDialogueOnEscape() override;

    /**
     * @return                          Levels each party seat has trained during this visit. The training time passes
     *                                  only when a member trains more levels than anyone has in the visit so far.
     */
    const std::vector<int> &trainedLevelsThisVisit() const { return _charactersTrainedLevels; }

    /**
     * Continues a visit that a saved game interrupted.
     *
     * @param levels                    What `trainedLevelsThisVisit` returned before the interruption.
     */
    void continueVisit(const std::vector<int> &levels) {
        if (levels.size() == _charactersTrainedLevels.size())
            _charactersTrainedLevels = levels;
    }

 protected:
    void mainDialogue();
    void trainDialogue();

 private:
    std::vector<int> _charactersTrainedLevels;
};
