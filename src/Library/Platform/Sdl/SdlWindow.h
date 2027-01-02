#pragma once

#include <SDL3/SDL.h>

#include <memory>
#include <string>

#include "Library/Platform/Interface/PlatformWindow.h"

class SdlPlatformSharedState;
class PlatformEventHandler;

class SdlWindow : public PlatformWindow {
 public:
    SdlWindow(SdlPlatformSharedState *state, SDL_Window *window, uint32_t id);
    virtual ~SdlWindow();

    virtual void setTitle(const std::string &title) override;
    virtual std::string title() const override;

    virtual void setIcon(RgbaImageView image) override;

    virtual void resize(const Sizei &size) override;
    virtual Sizei size() const override;
    virtual Sizei sizeInPixels() const override;

    virtual void setPosition(const Pointi &pos) override;
    virtual Pointi position() const override;

    virtual void setVisible(bool visible) override;
    virtual bool isVisible() const override;

    virtual void setResizable(bool resizable) override;
    virtual bool isResizable() const override;

    virtual void setWindowMode(PlatformWindowMode mode) override;
    virtual PlatformWindowMode windowMode() override;

    virtual void setOrientations(PlatformWindowOrientations orientations) override;
    virtual PlatformWindowOrientations orientations() override;

    virtual void setGrabsMouse(bool grabsMouse) override;
    virtual bool grabsMouse() const override;

    virtual void setMouseRelative(bool mouseRelative) override;
    virtual bool isMouseRelative() const override;

    virtual Marginsi frameMargins() const override;

    virtual void *nativeHandle() const override;

    virtual void activate() override;

    virtual void warpMouse(Pointi position) override;

    virtual std::unique_ptr<PlatformOpenGLContext> createOpenGLContext(const PlatformOpenGLOptions &options) override;

    /**
     * @return                          Pixels in a unit of the desktop, see `size()`. SDL gives the mouse in the units.
     */
    [[nodiscard]] float pixelDensity() const;

    uint32_t id() const {
        return _id;
    }

 private:
    SdlPlatformSharedState *_state = nullptr;
    SDL_Window *_window = nullptr;
    uint32_t _id = 0; // SDL window id, see SDL_GetWindowID.
};
