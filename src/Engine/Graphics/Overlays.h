#pragma once

#include <cstdint>
#include <array>

#include "Engine/Pid.h"

#include "Core/Time/Duration.h"

// TODO(pskelton): Overlays in MM7/ MM8 are blank so most of this isnt used. MM6 does have overlays - investigate if needed

struct ActiveOverlay {
    /**
     * @offset 0x4584B8
     */
    ActiveOverlay();

    /**
     * @offset 0x45855F
     */
    void Reset();

    int16_t indexToOverlayTable = 0;
    int16_t spriteFrameTime = 0;
    int16_t animLength = 0;
    int16_t screenSpaceX = 0;
    int16_t screenSpaceY = 0;
    Pid pid;
    int16_t projSize = 0;
    int fpDamageMod = 0;
};

struct ActiveOverlayList {
    /**
     * @offset 0x45BD50 (Chinese MM6, inlined in MM7)
     */
    void Reset();

    /**
     * @offset 0x4418B6
     */
    int _4418B6(int uOverlayID, Pid pid, Duration animLength, int fpDamageMod, int16_t projSize);

    std::array<ActiveOverlay, 50> pOverlays;
};

extern ActiveOverlayList *pActiveOverlayList;
