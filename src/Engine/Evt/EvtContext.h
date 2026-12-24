#pragma once

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Pid.h"

/**
 * When an event runs.
 */
enum class EvtMoment {
    EVT_DURING_GAME,
    EVT_DURING_MAP_LOAD, // The loading screen is still up, so status texts are dropped. An NPC dialogue waits for the first
                         // frame, like Archibald's on entering MM7's Land of the Giants, out12.evt event 1, and so does a
                         // movie, like MM6's outb2.evt event 213.
    EVT_DURING_MAP_LEAVE // The map changes right after the event, so nothing in it can wait.
};
using enum EvtMoment;

/**
 * Which event runs, and what it runs for.
 */
struct EvtContext {
    EvtContext() = default;
    EvtContext(EvtSource source, int eventId, Pid objectPid = Pid(), EvtMoment moment = EVT_DURING_GAME)
        : source(source), eventId(eventId), objectPid(objectPid), moment(moment) {}

    EvtSource source = EVT_SOURCE_MAP;
    int eventId = 0;

    /** Face or decoration that triggered the event, or empty when none did. */
    Pid objectPid;

    EvtMoment moment = EVT_DURING_GAME;
};
