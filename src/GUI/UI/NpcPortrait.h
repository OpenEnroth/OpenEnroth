#pragma once

#include <memory>

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Picture.h"

class GraphicsImage;

/**
 * Portrait of an NPC or a place in the right column of a dialogue, a button of 63 by 73 art pixels, with the portrait
 * frame around it when it has one. The panel's top left corner is the frame's, 4 pixels up and left of the portrait.
 */
class NpcPortrait : public CanvasPanel {
 public:
    NpcPortrait();
    virtual ~NpcPortrait() override;

    /**
     * @param portrait                  Picture of the NPC or the place.
     * @param framed                    Whether the portrait frame is drawn around it.
     */
    void setPortrait(std::shared_ptr<GraphicsImage> portrait, bool framed = true);

    [[nodiscard]] Button *button() {
        return &_button;
    }

 private:
    Picture _frame;
    Button _button;
};
