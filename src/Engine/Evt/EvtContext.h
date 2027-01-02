#pragma once

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Pid.h"

/**
 * When an event runs.
 */
enum class EvtMoment {
    EVT_MOMENT_GAME,
    EVT_MOMENT_MAP_LOAD, // The loading screen is still up, so status texts are dropped. An NPC dialogue or a movie waits
                         // for the first frame, like Archibald's dialogue on entering MM7's Land of the Giants,
                         // out12.evt event 1.
    EVT_MOMENT_MAP_LEAVE // The map changes right after the event, so nothing in it can wait.
};
using enum EvtMoment;

/**
 * Which event runs, and what it runs for.
 */
struct EvtContext {
    EvtContext() = default;
    EvtContext(EvtSource source, int eventId, Pid objectPid = Pid(), EvtMoment moment = EVT_MOMENT_GAME)
        : source(source), eventId(eventId), objectPid(objectPid), moment(moment) {}

    EvtSource source = EVT_SOURCE_MAP;
    int eventId = 0;

    /** Face or decoration that triggered the event, or empty when none did. */
    Pid objectPid;

    EvtMoment moment = EVT_MOMENT_GAME;
};
