#pragma once

#include "Core/Time/Duration.h"

/**
 * Clock that the timers and the blinking of the widgets go by.
 */
class Clock {
 public:
    virtual ~Clock() = default;

    /**
     * @return                          Real time since some moment before the start of the program.
     */
    [[nodiscard]] virtual Duration time() const = 0;
};
