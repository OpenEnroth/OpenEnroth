#pragma once

#include <string>
#include <memory>

#include "Library/Geometry/Size.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Margins.h"
#include "Library/Image/Image.h"

#include "Utility/Flags.h"

#include "PlatformOpenGLOptions.h"
#include "PlatformEnums.h"

class PlatformOpenGLContext;


/**
 * Abstraction for accessing platform-specific window API.
 *
 * This class is essentially an API handle and doesn't hold any state. Windows users can think about it as
 * a thin wrapper atop of `HWND`, so a name like `PlatformWindowApiHandle` might've been more suitable here.
 * Fortunately we're not writing in Java and prefer shorter names.
 *
 * Event processing & state storage can be done by subclassing `PlatformEventHandler` and then using it when calling
 * into `PlatformEventLoop`.
 */
class PlatformWindow {
 public:
    virtual ~PlatformWindow() = default;

    virtual void setTitle(const std::string &title) = 0;
    virtual std::string title() const = 0;

    virtual void setIcon(RgbaImageView image) = 0;
    // No getter, sorry.

    /**
     * @param size                      New size in units of the desktop, see `size()`.
     */
    virtual void resize(const Sizei &size) = 0;

    /**
     * @return                          Size in the units that the desktop places windows in. On a macOS Retina display
     *                                  a unit is two pixels, and on Wayland it can be more than one pixel too.
     */
    virtual Sizei size() const = 0;

    /**
     * @return                          Size in pixels of the screen, which is what the window is drawn with.
     */
    virtual Sizei sizeInPixels() const = 0;

    virtual void setPosition(const Pointi &pos) = 0;
    virtual Pointi position() const = 0;

    virtual void setVisible(bool visible) = 0;
    virtual bool isVisible() const = 0;

    virtual void setResizable(bool resizable) = 0;
    virtual bool isResizable() const = 0;

    virtual void setWindowMode(PlatformWindowMode mode) = 0;
    virtual PlatformWindowMode windowMode() = 0;

    virtual void setGrabsMouse(bool grabsMouse) = 0;
    virtual bool grabsMouse() const = 0;

    virtual void setOrientations(PlatformWindowOrientations orientations) = 0;
    virtual PlatformWindowOrientations orientations() = 0;

    /**
     * Setter for the relative mouse motion mode. When enabled for a given window, the cursor is hidden for that window
     * while it has focus, and relative mouse motion is properly handled (w/o window edge clamping).
     *
     * @param mouseRelative             Whether relative mouse motion mode should be enabled for this window.
     */
    virtual void setMouseRelative(bool mouseRelative) = 0;
    virtual bool isMouseRelative() const = 0;

    virtual Marginsi frameMargins() const = 0;

    /**
     * @return                          Pointer to the native window, e.g. `SDL_window` on SDL.
     */
    virtual void *nativeHandle() const = 0;

    virtual void activate() = 0;

    /**
     * Moves the mouse pointer inside this window.
     *
     * Note that this function has no corresponding getter, and this is intentional. Mouse pointer coords are passed
     * in mouse events, and it's the only place to get them from.
     *
     * Also note that this call might generate an `EVENT_MOUSE_MOVE` event.
     *
     * @param position                  Position to move the mouse pointer to, in pixels from the window's top left
     *                                  corner, as in the mouse events.
     */
    virtual void warpMouse(Pointi position) = 0;

    virtual std::unique_ptr<PlatformOpenGLContext> createOpenGLContext(const PlatformOpenGLOptions &options) = 0;
};
