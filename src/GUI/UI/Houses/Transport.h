#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Engine/Data/HouseEnums.h"

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIHouseEnums.h"
#include "GUI/Widgets/GuiTimer.h"
#include "GUI/GUIDialogues.h"

class TransportScreen : public HouseScreen {
 public:
    explicit TransportScreen(HouseId houseId);
    virtual ~TransportScreen() {}

 protected:
    virtual void buildPage(HousePageWidget *page) override;
    [[nodiscard]] virtual std::optional<HouseNotice> proprietorNotice(const HousePageWidget &page) const override;
    [[nodiscard]] virtual std::optional<std::string> proprietorTopicText(DialogueId topic) const override;
    virtual TopicResult houseDialogueOptionSelected(DialogueId option) override;
    [[nodiscard]] virtual bool canGoBack() const override {
        return !_paidRouteId; // Once the party has paid, it waits for the departure.
    }

 private:
    /**
     * Takes the gold for a trip and has the party wait on an empty page until it departs, or tells it that it can't
     * pay.
     *
     * @param topic                     Topic of the trip.
     * @return                          What the topic did.
     */
    TopicResult payForTrip(DialogueId topic);

    /**
     * Rests the party for the trip it paid for, moves it to the destination and leaves the house.
     */
    void depart();

 private:
    /**
     * @brief                               New function.
     *
     * @param schedule_id                   Index to transport_schedule.
     *
     * @return                              Number of days travel by transport will take with hireling modifiers.
     */
    int getTravelTimeTransportDays(int schedule_id) const;

    GuiTimer _departure{page()}; // Runs while the sound of a trip that the party paid for plays.
    std::optional<int> _paidRouteId; // Index into the transport schedule of the route the party paid for.
};

bool isTravelAvailable(HouseId houseId);
