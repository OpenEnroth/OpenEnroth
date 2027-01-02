#pragma once

#include <al.h> // NOLINT: not a C system header.

#include "Library/Audio/Interface/AudioEnums.h"
#include "Library/Pcm/PcmEnums.h"

ALenum translatePcmFormat(PcmBitness bitness, PcmChannels channels);
AudioState translateOpenALSourceState(ALint state);
