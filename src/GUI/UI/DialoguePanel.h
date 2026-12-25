#pragma once

#include <memory>
#include <string>

#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/GridPanel.h"

class GraphicsImage;

/**
 * What an NPC says, on a strip of leather along the bottom of the panel, as wide as the panel and as tall as the text.
 * A text too tall for the panel in the Arrus font is set in the smaller Create font. An empty text shows nothing.
 */
class DialoguePanel : public GridPanel {
 public:
    DialoguePanel();
    virtual ~DialoguePanel() override;

    void setText(std::string text);

 protected:
    virtual void placed() override;
    virtual void paintBackground(Renderer *renderer) override;

 private:
    Label _text;
    std::unique_ptr<GraphicsImage> _leather; // Vanilla's leather at the panel's width.
    std::unique_ptr<GraphicsImage> _endcap; // Vanilla's endcap above the leather at the panel's width.
};
