#pragma once

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Pid.h"

/**
 * Which event runs, and what it runs for.
 */
struct EvtContext {
    EvtContext() = default;
    EvtContext(EvtSource source, int eventId, Pid objectPid = Pid(), int actingCharacterIndex = -1,
               bool duringMapLoad = false)
        : source(source), eventId(eventId), objectPid(objectPid), actingCharacterIndex(actingCharacterIndex),
          duringMapLoad(duringMapLoad) {}

    EvtSource source = EVT_SOURCE_MAP;
    int eventId = 0;

    /** Face or decoration that triggered the event, or empty when none did. */
    Pid objectPid;

    /** Index of the character that the commands' `CHOOSE_ACTIVE` stands for, or -1 for the party's active character. */
    int actingCharacterIndex = -1;

    /** The loading screen is still up, so status texts are dropped and an NPC dialogue waits for the first frame,
     * like Archibald's on entering MM7's Land of the Giants, out12.evt event 1. */
    bool duringMapLoad = false;
};
