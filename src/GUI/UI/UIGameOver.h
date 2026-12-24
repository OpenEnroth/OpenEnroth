#pragma once

#include <memory>

#include "GUI/GUIWindow.h"
#include "GUI/UI/CertificateText.h"
#include "GUI/UI/Popups/ParchmentBox.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/FloatingPanel.h"

/**
 * The winner's certificate: its art filling the interface's area like a painting, and the text and the message box at
 * the interface scale over the parts of it where vanilla has them.
 */
class GUIWindow_GameOver : public GUIWindow {
 public:
    GUIWindow_GameOver();
    virtual ~GUIWindow_GameOver() override;

    virtual void close() override;

    virtual void paint(Renderer *renderer) override;

    /**
     * Shows the box with the developers' farewell, or once it's shown, closes the certificate and sends the party back
     * to Harmondale.
     */
    virtual void escape() override;

 protected:
    bool _showPopUp = false;

 private:
    /**
     * Goes a step on, see `escape()`.
     */
    void advance();

    /**
     * Saves the certificate as vanilla does, at 640x480, to `MM7_Win.Pcx`.
     */
    void saveCertificate();

 private:
    std::shared_ptr<GraphicsImage> _art;
    FloatingPanel _overArt; // The text and the message box, at their places over the art.
    CertificateText _text;
    ParchmentBox _box;
    Button _advanceButton; // Covers everything and advances the certificate.
};
