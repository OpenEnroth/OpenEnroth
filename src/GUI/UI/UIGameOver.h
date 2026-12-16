#pragma once

#include <memory>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Panel.h"

/**
 * The winner's certificate, filling the interface's area like a painting, with a message box over the part of it that
 * vanilla shows the box on.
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
    std::unique_ptr<GraphicsImage> _winnerCert;

 private:
    /**
     * Tree of the certificate, whose only widget is the place of the message box.
     */
    class GameOverGui : public Gui {
     public:
        explicit GameOverGui(GUIWindow_GameOver *gameOver);

     protected:
        virtual void prepareLayout(Sizei size) override;

     private:
        GUIWindow_GameOver *_gameOver = nullptr;
    };

    CanvasPanel _box;
    std::unique_ptr<GameOverGui> _gui;
};
