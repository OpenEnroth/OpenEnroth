#pragma once

#include <functional>
#include <utility>

#include "Widget.h"

/**
 * Rigid block of a vanilla screen whose drawing code works in 640x480 coordinates. The layout puts the block anywhere,
 * and the block runs its code under a renderer offset. `offset()` also leads from a point of the block back to the
 * vanilla point, for code that hit-tests against literals.
 *
 * The box starts at the size of the vanilla rectangle. A block whose content grows sets its box limits itself.
 */
class LegacyBlock : public Widget {
 public:
    using DrawFunction = std::function<void()>;

    LegacyBlock() = default;

    /**
     * @param legacyRect                Where the block is in the vanilla 640x480 layout.
     * @param draw                      Draws the block in vanilla coordinates. Can be empty.
     */
    LegacyBlock(const Recti &legacyRect, DrawFunction draw);

    void setLegacyRect(const Recti &legacyRect);

    [[nodiscard]] const Recti &legacyRect() const {
        return _legacyRect;
    }

    void setDrawFunction(DrawFunction draw) {
        _draw = std::move(draw);
    }

    /**
     * @return                          How far the block is from its vanilla place.
     */
    [[nodiscard]] Pointi offset() const;

    /**
     * Runs a function with the renderer offset of this block.
     *
     * @param function                  Function to run.
     */
    void withOffset(const DrawFunction &function) const;

    virtual void paint() override;

 private:
    Recti _legacyRect;
    DrawFunction _draw;
};
