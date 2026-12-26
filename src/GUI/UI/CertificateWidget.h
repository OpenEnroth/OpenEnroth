#pragma once

#include <array>
#include <memory>

#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/Label.h"

class GUIFont;

/**
 * Text of the winner's certificate: the party, the ending, the time it took and the score, in vanilla's lines. The
 * panel is vanilla's frame of the text, with the score line below it.
 */
class CertificateWidget : public CanvasWidget {
 public:
    CertificateWidget();
    virtual ~CertificateWidget() override;

 private:
    std::unique_ptr<GUIFont> _font;
    std::array<Label, 8> _lines;
};
