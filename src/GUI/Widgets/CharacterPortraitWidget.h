#pragma once

#include <memory>

#include "GUI/Toolkit/Widget.h"

class GraphicsImage;

/**
 * @param index                         Index of the character.
 * @return                              The character's face as it is now: talking, with an expression, or dead.
 */
[[nodiscard]] std::shared_ptr<GraphicsImage> characterFace(int index);

/**
 * A character's face, which moves as the one on the band does.
 */
class CharacterPortraitWidget : public Widget {
 public:
    /**
     * @param index                     Index of the character.
     */
    explicit CharacterPortraitWidget(int index);

    virtual void paint(Renderer *renderer) override;

 private:
    int _index = 0;
};
