#pragma once

#include "Core/Time/Duration.h"

/**
 * How long a key or an arrow is held before it repeats, see `TRIGGER_WITH_KEYREPEAT` and `AbstractSlider::setArrows()`.
 */
inline constexpr Duration AUTO_REPEAT_DELAY = Duration::fromRealtimeMilliseconds(500);

/**
 * Time between the repeats of a held key or arrow, a sixteenth of a second.
 */
inline constexpr Duration AUTO_REPEAT_INTERVAL = Duration::fromRealtimeSeconds(1) / 16;
