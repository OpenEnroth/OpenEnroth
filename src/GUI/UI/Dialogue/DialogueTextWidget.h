#pragma once

#include <memory>
#include <string>

#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/GridWidget.h"

#include "Library/Geometry/Size.h"

class GraphicsImage;

/**
 * What an NPC says, on a strip of leather along the bottom of the panel, as wide as the panel and as tall as the text.
 */
class DialogueTextWidget : public GridWidget {
 public:
    DialogueTextWidget();
    virtual ~DialogueTextWidget() override;

    /**
     * @param text                      The text, or an empty one to show nothing.
     * @param room                      Size in art pixels that the text has to fit into. It's set in the Arrus font, or
     *                                  in the smaller Create font when it's too tall in that one.
     */
    void setText(std::string text, Sizei room);

 protected:
    virtual void paintBackground(Renderer *renderer) override;

 private:
    Label _text;
    Sizei _room;
    std::unique_ptr<GraphicsImage> _leather; // Vanilla's leather at the panel's width.
    std::unique_ptr<GraphicsImage> _endcap; // Vanilla's endcap above the leather at the panel's width.
};
