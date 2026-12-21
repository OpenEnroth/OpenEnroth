#pragma once

#include <memory>

#include "GUI/GUIWindow.h"
#include "GUI/UI/CertificateText.h"
#include "GUI/UI/ParchmentBox.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/CanvasPanel.h"

/**
 * The winner's certificate: its art filling the interface's area like a painting, and the text and the message box at
 * the interface scale over the parts of it where vanilla has them.
 */
class GUIWindow_GameOver : public GUIWindow {
 public:
    GUIWindow_GameOver();
    virtual ~GUIWindow_GameOver();

    virtual void Update() override;
    virtual Gui *gui() override;

    [[nodiscard]] virtual bool takesEscape() const override {
        return true;
    }

    /**
     * Shows the box with the game's totals, or once it's shown, closes the certificate and sends the party back to
     * Harmondale.
     */
    virtual void escape() override;

    /**
     * Shows the box with the game's totals over the certificate, or once it's shown, sends the party back to
     * Harmondale.
     *
     * @return                          Whether the window should close.
     */
    bool advance();

 protected:
    bool _showPopUp = false;

 private:
    /**
     * Tree of the certificate: its text and the message box at their places over the art, under a button that covers
     * it all and advances the certificate.
     */
    class GameOverGui : public Gui {
     public:
        explicit GameOverGui(GUIWindow_GameOver *gameOver);

     protected:
        virtual void prepareLayout(Sizei size) override;

     private:
        GUIWindow_GameOver *_gameOver = nullptr;
    };

    /**
     * Saves the certificate as vanilla does, at 640x480, to `MM7_Win.Pcx`.
     */
    void saveCertificate();

 private:
    std::shared_ptr<GraphicsImage> _art;
    CanvasPanel _canvas;
    CertificateText _text;
    ParchmentBox _box;
    Button _advanceButton;
    std::unique_ptr<GameOverGui> _gui;
};
