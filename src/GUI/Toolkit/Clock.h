#pragma once

#include <cstdint>

/**
 * Clock that the timers and the animations of the widgets go by.
 */
class Clock {
 public:
    virtual ~Clock() = default;

    /**
     * @return                          Milliseconds of real time since some moment before the start of the program.
     */
    [[nodiscard]] virtual std::int64_t tickCount() const = 0;
};
