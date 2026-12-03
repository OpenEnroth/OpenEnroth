#pragma once

#include <optional>

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

/**
 * Which event runs, and what it runs for.
 */
struct EvtContext {
    EvtContext() = default;
    EvtContext(EvtSource source, int eventId, Pid objectPid = Pid(), bool duringMapLoad = false)
        : source(source), eventId(eventId), objectPid(objectPid), duringMapLoad(duringMapLoad) {}
    EvtContext(EvtSource source, int eventId, Pid objectPid, Vec3f objectPoint)
        : source(source), eventId(eventId), objectPid(objectPid), objectPoint(objectPoint) {}

    EvtSource source = EVT_SOURCE_MAP;
    int eventId = 0;

    /** Face or decoration that triggered the event, or empty when none did. */
    Pid objectPid;

    /** Where the player's click or Space press hit `objectPid`, if the event started that way. */
    std::optional<Vec3f> objectPoint;

    /** The loading screen is still up, so status texts are dropped and an NPC dialogue waits for the first frame,
     * like Archibald's on entering MM7's Land of the Giants, out12.evt event 1. */
    bool duringMapLoad = false;
};
