#pragma once

#include <array>
#include <memory>

#include "GUI/GUIWindow.h"
#include "GUI/UI/CertificateText.h"
#include "GUI/UI/ParchmentBox.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/CanvasPanel.h"

class GUIFont;

/**
 * The winner's certificate: its art filling the interface's area like a painting, and the text and the message box at
 * the interface scale over the parts of it where vanilla has them.
 */
class GUIWindow_GameOver : public GUIWindow {
 public:
    explicit GUIWindow_GameOver(UIMessageType releaseEvent = UIMSG_OnGameOverWindowClose);
    virtual ~GUIWindow_GameOver();

    virtual void Update() override;
    virtual Gui *gui() override;

    bool toggleAndTestFinished();

 protected:
    UIMessageType _releaseEvent = UIMSG_0;
    bool _showPopUp = false;

 private:
    /**
     * Tree of the certificate: its text and the message box at their places over the art.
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
    std::unique_ptr<GameOverGui> _gui;
};
