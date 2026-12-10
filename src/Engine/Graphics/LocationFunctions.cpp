#include "LocationFunctions.h"

#include <cassert>

#include "Indoor.h"
#include "Outdoor.h"

LevelType uCurrentlyLoadedLevelType = LEVEL_NULL;

//----- (00450DA3) --------------------------------------------------------
bool GetAlertStatus() {
    int result;

    // Like vanilla MM7, reads the outdoor alert status indoors and the indoor one outdoors.
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        result = pOutdoor->ddm.alertStatus;
    } else {
        result = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR ? pIndoor->dlv.alertStatus : 0;
    }

    return result;
}

LocationInfo &currentLocationInfo() {
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        return pIndoor->dlv;
    } else {
        assert(uCurrentlyLoadedLevelType == LEVEL_OUTDOOR);
        return pOutdoor->ddm;
    }
}
