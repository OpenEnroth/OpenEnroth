#pragma once

#include <vector>
#include <cstdint>

#include "Engine/Data/DecorationEnums.h"

#include "Library/Geometry/Vec.h"

#include "Utility/Flags.h"

enum class LevelDecorationFlag : uint16_t {
    LEVEL_DECORATION_TRIGGERED_BY_TOUCH = 0x01,
    LEVEL_DECORATION_TRIGGERED_BY_MONSTER = 0x02,
    LEVEL_DECORATION_TRIGGERED_BY_OBJECT = 0x04,
    LEVEL_DECORATION_VISIBLE_ON_MAP = 0x08,
    LEVEL_DECORATION_CHEST = 0x10,
    LEVEL_DECORATION_INVISIBLE = 0x20,
    LEVEL_DECORATION_OBELISK_CHEST = 0x40,
};
using enum LevelDecorationFlag;
MM_DECLARE_FLAGS(LevelDecorationFlags, LevelDecorationFlag)
MM_DECLARE_OPERATORS_FOR_FLAGS(LevelDecorationFlags)

struct LevelDecoration {
    /**
     * @offset 0x4583B0
     */
    LevelDecoration();

    /**
     * @offset 0x450929
     */
    int GetGlobalEvent();

    /**
     * @offset 0x44C2F4
     */
    bool IsInteractive();

    /**
     * @offset 0x47A825
     */
    bool IsObeliskChestActive();

    DecorationId uDecorationDescID = DECORATION_NULL;
    LevelDecorationFlags uFlags;
    Vec3f vPosition;
    int32_t _yawAngle = 0; // Only used for party spawn points, see `MapStartPoint`.
    uint16_t uCog = 0;
    uint16_t uEventID = 0;
    uint16_t uTriggerRange = 0;
    int16_t eventVarId = 0;
};

extern std::vector<LevelDecoration> pLevelDecorations;
extern std::vector<int> decorationsWithSound;

void RespawnGlobalDecorations();
