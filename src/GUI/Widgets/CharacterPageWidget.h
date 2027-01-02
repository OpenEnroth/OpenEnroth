#pragma once

#include <memory>
#include <string>

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/Label.h"

#include "Library/Geometry/Rect.h"

class Character;
class GraphicsImage;

/**
 * Page of the character screen that has a line with a title above the boxes of its background, 460 by 344 art pixels.
 */
class CharacterPageWidget : public CanvasWidget {
 public:
    /**
     * @param background                Art of the page.
     */
    explicit CharacterPageWidget(std::shared_ptr<GraphicsImage> background);

 protected:
    /**
     * @param label                     Label to add to the line above the boxes.
     * @param alignment                 Where on the line it is.
     */
    void addHeaderLabel(Label *label, LabelAlignment alignment);

    /**
     * @param character                 A character.
     * @return                          Text with the skill points that the character can spend.
     */
    [[nodiscard]] static std::string skillPointsText(const Character &character);

 protected:
    static constexpr Recti HEADER_BOX = {12, 9, 436, 18};
    static constexpr int TEXT_INSET = 6; // From the edges of a box to its text.
};
