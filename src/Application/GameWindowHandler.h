#pragma once

#include <memory>
#include <tuple>
#include <vector>

#include "Library/Fsm/FsmEventHandler.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Application/PlatformApplicationAware.h"
#include "Library/Geometry/Size.h"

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

 private:
    friend class PlatformIntrospection;

    void OnMouseLeftClick(Pointi position, bool isDoubleClick);
    void OnMouseRightClick(Pointi position);
    void OnMouseLeftUp();
    void OnMouseRightUp();
    void OnMouseLeftDoubleClick(Pointi position);
    void OnMouseRightDoubleClick(Pointi position);
    void OnMouseMove(Pointi position, Pointi relative, bool left_button, bool right_button);
    void OnScreenshot();
    void OnKey(PlatformKey key);
    bool OnChar(PlatformKey key, int c);
    void OnFocus();
    void OnFocusLost();
    void OnPaint();
    void OnActivated();
    void OnDeactivated();
    void OnToggleWindowMode();

    /**
     * Handles the keys for a screenshot and for the window mode.
     *
     * @param key                       Key that was pressed.
     * @param isAutoRepeat              Whether the press comes from a held key.
     * @return                          Whether the key is one of them.
     */
    bool handleGlobalKey(PlatformKey key, bool isAutoRepeat);

    /**
     * @param key                       Key or gamepad button that was pressed.
     * @param mods                      Modifiers that were held down.
     * @param isAutoRepeat              Whether the press comes from a held key.
     * @return                          Whether nothing else should see the press.
     */
    bool handleKeyPress(PlatformKey key, PlatformModifiers mods, bool isAutoRepeat);
    void handleKeyRelease(PlatformKey key);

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
    virtual bool gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadAxisEvent(const PlatformGamepadAxisEvent *event) override;

 private:
    std::shared_ptr<Io::Mouse> mouse = nullptr;
    bool _closing = false;
};
