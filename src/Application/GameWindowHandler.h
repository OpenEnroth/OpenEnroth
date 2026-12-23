#pragma once

#include <memory>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "GUI/Widgets/GuiTimer.h"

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

    /**
     * Lays the active window's tree out if it has to be, see `layOutActiveGui()`, and then delivers the event.
     *
     * @param event                     The event.
     * @return                          Whether the event was handled.
     */
    virtual bool event(const PlatformEvent *event) override;

 private:
    friend class PlatformIntrospection;

    void OnMouseLeftClick(bool isDoubleClick);
    void OnMouseRightClick();
    void OnMouseLeftUp();
    void OnMouseRightUp();
    void OnMouseMove(Pointi relative, PlatformMouseButtons buttons);
    void OnScreenshot();
    void OnFocus();
    void OnFocusLost();
    void OnPaint();
    void OnActivated();
    void OnDeactivated();
    void OnToggleWindowMode();

    /**
     * Gives a key to the text input, to the command keys, see `handleCommandKey()`, to the inventory key, see
     * `handleInventoryKey()`, and then to the active window's tree, see `Gui::keyPress()`. A press that the tree
     * doesn't take opens the console or goes to the quick save keys, see `handleQuickSaveKeys()`. A repeated press goes
     * only to the text input and the tree, and a typed key opens no inventory and saves or loads nothing.
     *
     * @param key                       The key pressed.
     * @param mods                      Modifiers held.
     * @param isAutoRepeat              Whether the key is held and the press repeats it.
     */
    void handleKeyPress(PlatformKey key, PlatformModifiers mods, bool isAutoRepeat);

    /**
     * Repeats the press of a key while it's held, see `AUTO_REPEAT_DELAY`. As with the system's repeats, the press of
     * another key ends it, unless the key is for the next character or for taking items from a chest. The system's
     * repeats take over while text is typed.
     *
     * @param key                       Key of the keyboard that was pressed.
     * @param mods                      Modifiers held.
     */
    void startRepeating(PlatformKey key, PlatformModifiers mods);
    void handleKeyRelease(PlatformKey key);

    /**
     * Does what the screenshot, window mode and mouse look keys do.
     *
     * @param key                       The key pressed.
     * @return                          Whether the key was one of them.
     */
    bool handleCommandKey(PlatformKey key);

    /**
     * Posts the command of the inventory key on the game screen, unless the game is paused. It runs in the next frame,
     * after a quick spell and after the screen that the window's shortcut for the same key opens.
     *
     * @param key                       The key pressed.
     */
    void handleInventoryKey(PlatformKey key);

    /**
     * Posts the commands of the quick save and quick load keys while a game runs: the game is saved only from the game
     * screen, and the quick save is loaded also from the screens over it.
     *
     * @param key                       The key pressed.
     */
    void handleQuickSaveKeys(PlatformKey key);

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
    struct HeldKey {
        PlatformModifiers mods = 0;
        GuiTimer repeatTimer;
    };

    std::shared_ptr<Io::Mouse> mouse = nullptr;
    std::unordered_map<PlatformKey, HeldKey> _heldKeys; // Has the released ones too, their timers stop at the next timeout.
    bool _closing = false;
    int _wheelDelta = 0; // Turn of the wheel short of a whole notch, in eighths of a degree.
};
