#pragma once

#include "GUI/Widgets/CanvasPanel.h"

/**
 * Panel of the game screen made from a piece of the vanilla frame, with its controls where the art has them. It knows
 * its place in the vanilla 640x480 layout, for code that hit-tests against vanilla coordinates.
 */
class HudPanel : public CanvasPanel {
 public:
    /**
     * @param legacyRect                Where the panel is in the vanilla layout. The panel starts at its size.
     */
    explicit HudPanel(const Recti &legacyRect);

    [[nodiscard]] const Recti &legacyRect() const {
        return _legacyRect;
    }

    /**
     * @return                          How far the panel is from its vanilla place, in art pixels.
     */
    [[nodiscard]] Pointi offset() const;

 private:
    Recti _legacyRect;
};
