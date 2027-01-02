#pragma once

#include <vector>

#include "Engine/Data/PortraitFrameData.h"

#include "Core/Time/Duration.h"

struct PortraitFrameTable {
    /**
     * @offset 0x494AED
     */
    int animationId(PortraitId portrait);
    Duration animationDuration(PortraitId portrait);

    /**
     * @offset 0x494B10
     */
    int animationFrameIndex(int animationId, Duration frameTime);

    std::vector<PortraitFrameData> pFrames;
};

extern PortraitFrameTable *pPortraitFrameTable;
