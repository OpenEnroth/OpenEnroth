#pragma once

#include <optional>
#include <unordered_map>
#include <vector>
#include <string>

#include "Engine/Evt/EvtInstruction.h"

class Blob;

struct EventTrigger {
    int eventId = 0;
    int eventStep = 0;
};

class EvtProgram {
 public:
    static EvtProgram load(const Blob &rawData);

    /**
     * @param eventId                   Event to add to.
     * @param ir                        Instruction to add. A `MouseOver` becomes the hint of the event and not one
     *                                  of its instructions. A second `MouseOver` for the same event is dropped, and
     *                                  so is a `LocationName`.
     */
    void add(int eventId, EvtInstruction ir);
    void clear();

    bool hasEvent(int eventId) const {
        return _eventsById.contains(eventId);
    }

    /**
     * @return                          Ids of all events, in ascending order.
     */
    std::vector<int> eventIds() const;

    /**
     * @param eventId                   Event id.
     * @param step                      Step in the script to get event for.
     * @return                          Reference to an instruction for the given `eventId` and `step`.
     * @throws Exception                If the instruction doesn't exist for the provided `eventId` and `step`.
     */
    const EvtInstruction &instruction(int eventId, int step) const;

    /**
     * @param eventId                   Event id.
     * @return                          The event's instructions in step order, without its hint.
     * @throws Exception                If there is no event for the provided `eventId`.
     */
    const std::vector<EvtInstruction>& function(int eventId) const;

    /**
     * @param triggerType               Event type to look for.
     * @return                          List of all event positions that have the given event type.
     */
    std::vector<EventTrigger> enumerateTriggers(EvtOpcode triggerType);

    /**
     * @param eventId                   Event id to check.
     * @return                          Whether the event shows a hint and does nothing else. That is, it has a hint
     *                                  and its step 0, if it has one, is an `Exit`.
     */
    bool isHintOnly(int eventId) const;

    /**
     * @param eventId                   Event id to check.
     * @return                          Whether running the event does something. That is, a script exists for it
     *                                  and its step 0 is neither `Exit` nor a trigger header like `OnTimer`.
     */
    bool isInteractive(int eventId) const;

    /**
     * @param eventId                   Event id to check.
     * @return                          Index of the event's hint in the map's strings, if the event has a hint.
     */
    std::optional<int> hintTextId(int eventId) const;

    /**
     * @param eventId                   Event id to check.
     * @return                          House whose name the event shows in place of its hint, `HOUSE_INVALID` if it
     *                                  shows the hint itself or has none. An event with a hint that enters a house
     *                                  shows the name of the house.
     */
    HouseId hintHouseId(int eventId) const;

    /**
     * @param eventId                   Event id to check.
     * @return                          Hint to show, if any. For an event that enters a house, it's the name of the
     *                                  house and not the event's own text. Note that unlike `function()`, this
     *                                  function returns an empty string for non-existent events.
     */
    std::string hint(int eventId) const;

    /**
     * Logs one event at trace level.
     *
     * @param eventId                   Event to log.
     * @param source                    Evt file this program was loaded from.
     */
    void dump(int eventId, EvtSource source) const;

 private:
    struct Event {
        std::optional<int> hintTextId; // Index into the map's strings.
        std::vector<EvtInstruction> instructions;
    };

    std::unordered_map<int, Event> _eventsById;
};
