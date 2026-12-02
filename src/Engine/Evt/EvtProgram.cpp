#include "EvtProgram.h"

#include <algorithm>
#include <ranges>
#include <tuple>
#include <vector>
#include <utility>
#include <string>

#include "Engine/Tables/HouseTable.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"

#include "Library/Logger/Logger.h"

#include "Library/Binary/BinarySerialization.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/MemoryInputStream.h"
#include "Utility/MapAccess.h"
#include "Utility/Exception.h"

/**
 * @param textId                        Index into the map's strings.
 * @return                              The string, or an empty one if the index is past their end.
 */
static std::string levelString(int textId) {
    return textId < engine->_levelStrings.size() ? engine->_levelStrings[textId] : std::string();
}

EvtProgram EvtProgram::load(const Blob &rawData) {
    EvtProgram result;

    const uint8_t *pos = reinterpret_cast<const uint8_t *>(rawData.data());
    const uint8_t *const end = pos + rawData.size();
    while (pos < end) {
        size_t size = *pos + 1; // +1 because we also count the size byte.
        if (size < 5)
            throw Exception("Invalid evt record size: expected at least {}, got {}", 5, size);
        if (pos + size > end)
            throw Exception("Encountered corrupted evt binary data");
        MemoryInputStream stream(pos + 1, size - 1); // offset is 1 because we are skipping the `size` byte - it was already read
        uint16_t eventId = 0;
        deserialize(stream, &eventId);
        result.add(eventId, EvtInstruction::parse(stream));
        pos += size;
    }

    return result;
}

void EvtProgram::add(int eventId, EvtInstruction ir) {
    Event &event = _eventsById[eventId];
    if (ir.opcode == EVENT_MouseOver) {
        if (!event.hintTextId) // MM7's out06.evt gives event 303 two hints and two bodies, and the first body is the one that runs.
            event.hintTextId = ir.data.text_id;
    } else if (ir.opcode != EVENT_LocationName) { // MM6's name of the map, OpenEnroth takes the name from the map table.
        event.instructions.push_back(std::move(ir));
    }
}

void EvtProgram::clear() {
    _eventsById.clear();
}

const EvtInstruction &EvtProgram::instruction(int eventId, int step) const {
    for (const EvtInstruction &ir : function(eventId))
        if (ir.step == step)
            return ir;
    throw Exception("Event {}:{} not found", eventId, step);
}

const std::vector<EvtInstruction>& EvtProgram::function(int eventId) const {
    const Event *result = valuePtr(_eventsById, eventId);
    if (!result)
        throw Exception("Event {} not found", eventId);
    return result->instructions;
}

std::vector<EventTrigger> EvtProgram::enumerateTriggers(EvtOpcode triggerType) {
    std::vector<EventTrigger> result;

    for (const auto &[id, event] : _eventsById) {
        for (const EvtInstruction &ir : event.instructions) {
            // As retarded as it might look, there are scripts that have THREE EVENT_OnLongTimer instructions.
            // Thus, we might have several event triggers for the same event id.
            if (ir.opcode == triggerType) {
                EventTrigger trigger;
                trigger.eventId = id;
                trigger.eventStep = ir.step;
                result.push_back(trigger);
            }
        }
    }

    // Need to sort the result so that the order doesn't depend on how the events were laid out in the hash map.
    std::ranges::sort(result, std::less(), [] (const EventTrigger &value) { return std::tie(value.eventId, value.eventStep); }); // NOLINT
    return result;
}

bool EvtProgram::isHintOnly(int eventId) const {
    const Event *event = valuePtr(_eventsById, eventId);
    if (!event || !event->hintTextId)
        return false;

    return event->instructions.empty() || event->instructions[0].opcode == EVENT_Exit;
}

bool EvtProgram::isInteractive(int eventId) const {
    const Event *event = valuePtr(_eventsById, eventId);
    if (!event)
        return false;

    auto ir = std::ranges::find(event->instructions, 0, &EvtInstruction::step);
    if (ir == event->instructions.end())
        return false;

    switch (ir->opcode) {
    case EVENT_Exit:
    case EVENT_OnTimer:
    case EVENT_OnMapReload:
    case EVENT_OnLongTimer:
    case EVENT_OnCanShowDialogItemCmp:
    case EVENT_OnMapLeave:
    case EVENT_OnDateTimer:
        return false;
    default:
        return true;
    }
}

std::string EvtProgram::hint(int eventId) const {
    const Event *event = valuePtr(_eventsById, eventId);
    if (!event || !event->hintTextId)
        return {};

    auto house = std::ranges::find(event->instructions, EVENT_SpeakInHouse, &EvtInstruction::opcode);
    if (house != event->instructions.end() && houseTable.indices().contains(house->data.house_id))
        return houseTable[house->data.house_id].name;

    return levelString(*event->hintTextId);
}

void EvtProgram::dump(int eventId, EvtSource source) const {
    const Event *event = valuePtr(_eventsById, eventId);
    if (event) {
        MM_TRACE("Event: {}", eventId);
        if (event->hintTextId)
            MM_TRACE("Hint: \"{}\"", levelString(*event->hintTextId));
        for (const EvtInstruction &ir : event->instructions)
            MM_TRACE("{}", ir.toString(source));
    } else {
        MM_TRACE("Event {} not found", eventId);
    }
}
