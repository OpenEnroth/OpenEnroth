#pragma once

#include <array>
#include <memory>

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Label.h"

#include "Library/Geometry/Rect.h"

class GUIFont;

inline constexpr Recti CERTIFICATE_TEXT_FRAME(84, 60, 469, 338); // Frame of the text on the certificate, centered on the art's axis at x 318.5.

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
