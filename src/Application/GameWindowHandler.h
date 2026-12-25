#pragma once

#include <memory>
#include <tuple>

#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Application/PlatformApplicationAware.h"
#include "Library/Geometry/Size.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Geometry/Point.h"

namespace Io {
class Mouse;
} // namespace Io

class GameConfig;

class GameWindowHandler : public PlatformEventFilter, private PlatformApplicationAware {
 public:
    GameWindowHandler();
    virtual ~GameWindowHandler();

    // TODO(captainurist): this probably doesn't even belong here. Find a place to move to.
    void UpdateWindowFromConfig(const GameConfig *config);
    void UpdateConfigFromWindow(GameConfig *config);
    std::tuple<int, Pointi, Sizei> GetWindowConfigPosition(const GameConfig *config);
    std::tuple<int, Pointi, Sizei> GetWindowRelativePosition(Pointi *position = nullptr);

    /**
     * @return                          Whether the player closed the window, which ends the program.
     */
    [[nodiscard]] bool isClosing() const {
        return _isClosing;
    }

 private:
    friend class PlatformIntrospection;

    void OnScreenshot();
    void OnFocus();
    void OnFocusLost();
    void OnPaint();
    void OnActivated();
    void OnDeactivated();
    void OnToggleWindowMode();

    /**
     * Fits the renderer and the interface to the size of the window.
     */
    void updateRenderSize();

    /**
     * @param event                     Mouse event.
     * @return                          The event for the interface, at the crosshair with mouse look, see
     *                                  `Io::Mouse::position()`.
     */
    [[nodiscard]] PlatformMouseEvent atCursor(const PlatformMouseEvent *event) const;

    /**
     * Does what the screenshot and window mode keys do, which work whatever the interface shows.
     *
     * @param key                       The key pressed.
     * @param isAutoRepeat              Whether the press comes from a held key, which does nothing more.
     * @return                          Whether the key was one of them.
     */
    bool handleGlobalKey(PlatformKey key, bool isAutoRepeat);

    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
    virtual bool keyReleaseEvent(const PlatformKeyEvent *event) override;
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event) override;
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event) override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;
    virtual bool moveEvent(const PlatformMoveEvent *event) override;
    virtual bool resizeEvent(const PlatformResizeEvent *event) override;
    virtual bool activationEvent(const PlatformWindowEvent *event) override;
    virtual bool closeEvent(const PlatformWindowEvent *event) override;
    virtual bool gamepadConnectionEvent(const PlatformGamepadEvent *event) override;

 private:
    std::shared_ptr<Io::Mouse> mouse = nullptr;
    bool _isClosing = false;
};
