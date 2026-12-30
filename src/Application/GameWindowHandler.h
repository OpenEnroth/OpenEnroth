#pragma once

#include <memory>
#include <tuple>
#include <vector>

#include "GUI/GUIEnums.h"

#include "Library/Fsm/FsmEventHandler.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Application/PlatformApplicationAware.h"
#include "Library/Platform/Proxy/ProxyEventLoop.h"
#include "Library/Geometry/Size.h"

#include "Utility/IndexedArray.h"

namespace Io {
class Mouse;
} // namespace Io

class GameConfig;

class GameWindowHandler : public PlatformEventFilter, public ProxyEventLoop, private PlatformApplicationAware {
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
    void OnMouseMove(Pointi position, Pointf relative, bool left_button, bool right_button);
    void OnScreenshot();
    void OnKey(PlatformKey key);
    void OnFocus();
    void OnFocusLost();
    void OnPaint();
    void OnActivated();
    void OnDeactivated();
    void OnToggleWindowMode();

    /**
     * Types a key into a text field, or sets a key binding to it.
     *
     * @param key                       Key to type.
     * @param mods                      Keyboard modifiers.
     * @return                          Whether there was a text field or a key binding waiting for a key.
     */
    bool typeKey(PlatformKey key, PlatformModifiers mods);

    /**
     * @param key                       Key to check.
     * @return                          Whether the key belongs to the gamepad's right stick while that turns the camera
     *                                  in mouse look, and so doesn't press buttons.
     */
    bool turnsCamera(PlatformKey key) const;

    void handleKeyPress(PlatformKey key, PlatformModifiers mods);
    void handleKeyRelease(PlatformKey key);

    virtual void processMessages(PlatformEventHandler *eventHandler) override;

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
    /**
     * What a key did when it was pressed. Its repeats do the same, the system's repeats if it was typed, and the ones
     * of `InputTracker` if it pressed a button. Once the text field or the button is gone, they do nothing.
     */
    struct KeyPress {
        bool isTyped = false;
        bool isButtonPressed = false;
        UIMessageType buttonMsg = UIMSG_0;
        unsigned buttonMsgParam = 0;
    };

    std::shared_ptr<Io::Mouse> mouse = nullptr;
    bool _closing = false;

    // TODO(captainurist): Belongs in the input-action dispatcher that KeyboardInputHandler has a TODO for.
    IndexedArray<KeyPress, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _lastPresses;
};
