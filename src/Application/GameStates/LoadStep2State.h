#pragma once

#include <Library/Fsm/FsmState.h>
#include <memory>

class GraphicsImage;

struct PaintingPlacement;

class LoadStep2State : public FsmState {
 public:
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    /**
     * @param placement                 Where the painting behind the copyright is.
     */
    void _drawMM7CopyrightWindow(const PaintingPlacement &placement);
    std::shared_ptr<GraphicsImage> _fullscreenTexture;
    bool _isFirstPass = false;
};
