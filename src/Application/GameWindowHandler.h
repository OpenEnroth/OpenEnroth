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
    void OnMouseMove(Pointi position, Pointi relative, PlatformMouseButtons buttons);
    void OnScreenshot();
    void OnFocus();
    void OnFocusLost();
    void OnPaint();
    void OnActivated();
    void OnDeactivated();
    void OnToggleWindowMode();

    /**
     * Gives a key to the text input, to the command keys, see `handleCommandKey()`, and then to Arcomage or to the
     * windows. A key that the focus wants as a key press, see `focusOverridesShortcuts()`, and a key that the text
     * input took skip the shortcuts, see `activateShortcut()`, and the rest goes to the focus, see
     * `deliverKeyPress()`. A key that none of them takes opens or closes the console when it's the console key.
     *
     * @param key                       The key pressed.
     * @param mods                      Modifiers held.
     * @param isAutoRepeat              Whether the key is held and the press repeats it.
     */
    void handleKeyPress(PlatformKey key, PlatformModifiers mods, bool isAutoRepeat);
    void handleKeyRelease(PlatformKey key);

    /**
     * Does what the screenshot, window mode and mouse look keys do. They act before a movie stops and before Arcomage
     * or the windows see the key.
     *
     * @param key                       The key pressed.
     * @return                          Whether the key was one of them.
     */
    bool handleCommandKey(PlatformKey key);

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
    int _wheelDelta = 0; // Turn of the wheel short of a whole notch, in eighths of a degree.
};
