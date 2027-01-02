#pragma once

#include <string>

#include "Engine/Data/SoundEnums.h"

#include "Utility/Memory/Blob.h"


class SoundInfo {
 public:
    bool Is3D() { return flags & SOUND_FLAG_3D; }

 public:
    std::string name;
    SoundType type = SOUND_TYPE_UNKNOWN;
    SoundId soundId = SOUND_Invalid;
    SoundFlags flags;
};
