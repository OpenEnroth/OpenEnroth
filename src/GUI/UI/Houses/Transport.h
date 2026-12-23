#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/Widgets/GuiTimer.h"

class GUIWindow_Transport : public GUIWindow_House {
 public:
    explicit GUIWindow_Transport(HouseId houseId);
    virtual ~GUIWindow_Transport() {}

    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    virtual void houseSpecificDialogue() override;
    virtual std::vector<DialogueId> listDialogueOptions() override;
    virtual void updateDialogueOnEscape() override;

 protected:
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;

    void mainDialogue();

    /**
     * Takes the gold for a trip and has the party wait on an empty page until it departs, or tells it that it can't
     * pay.
     *
     * @param topic                     Topic of the trip.
     * @return                          What the topic did.
     */
    TopicResult payForTrip(DialogueId topic);

    /**
     * Sends the paid party on its way: rests it for the trip, and has it arrive in the next frame.
     */
    void depart();

    /**
     * Moves the party to the destination it paid for and leaves the house.
     */
    void arrive();

 private:
    /**
     * @brief                               New function.
     *
     * @param schedule_id                   Index to transport_schedule.
     *
     * @return                              Number of days travel by transport will take with hireling modifiers.
     */
    int getTravelTimeTransportDays(int schedule_id) const;

    GuiTimer _departure; // Runs while the sound of a trip that the party paid for plays.
    std::optional<int> _paidRouteId; // Index into the transport schedule of the route the party paid for.
};

bool isTravelAvailable(HouseId houseId);
