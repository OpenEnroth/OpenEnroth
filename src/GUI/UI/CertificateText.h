#pragma once

#include <array>
#include <memory>

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Label.h"

class GUIFont;

/**
 * Text of the winner's certificate: the party, the ending, the time it took and the score, in vanilla's lines. The
 * panel is vanilla's frame of the text, with the score line below it.
 */
class CertificateText : public CanvasPanel {
 public:
    CertificateText();
    virtual ~CertificateText() override;

 private:
    std::unique_ptr<GUIFont> _font;
    std::array<Label, 8> _lines;
};
