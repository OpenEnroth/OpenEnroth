#pragma once

#include <memory>
#include <tuple>
#include <unordered_set>

#include "Library/Fsm/FsmEventHandler.h"
#include "Library/Platform/Interface/PlatformEvents.h"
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

    void OnMouseLeftClick(const PlatformMouseEvent *event);
    void OnMouseRightClick(const PlatformMouseEvent *event);

    void OnScreenshot();
    void OnFocus();
    void OnFocusLost();
    void OnPaint();
    void OnActivated();
    void OnDeactivated();
    void OnToggleWindowMode();

    /**
     * Gives a key to the text input, or to the key options when they wait for a binding, to the command keys, see
     * `handleCommandKey()`, and then to the interface, see `Gui::event()`. A press that the interface doesn't take opens
     * the console or goes to the quick save keys, see `handleQuickSaveKeys()`. A press that the player's system repeats
     * goes only to the text input, and a key that the text input takes to the command keys alone.
     *
     * @param event                     The press.
     * @return                          Whether the press is used up. One that isn't goes to the world.
     */
    bool handleKeyPress(const PlatformKeyEvent *event);

    /**
     * Presses or releases a key of a gamepad when it goes down or up. A stick reports each move, also between two
     * positions that both hold its key.
     *
     * @param key                       Key of the gamepad, or the direction of a stick.
     * @param isDown                    Whether it's down now.
     */
    void updateGamepadKey(PlatformKey key, bool isDown);

    /**
     * @param event                     Mouse event.
     * @return                          The event for the interface, at the crosshair with mouse look, see
     *                                  `Io::Mouse::pixel()`.
     */
    [[nodiscard]] PlatformMouseEvent atCursor(const PlatformMouseEvent *event) const;

    /**
     * Does what the screenshot, window mode and mouse look keys do.
     *
     * @param key                       The key pressed.
     * @return                          Whether the key was one of them.
     */
    bool handleCommandKey(PlatformKey key);

    /**
     * Does what the quick save and quick load keys do while a game runs: the game is saved only from the game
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
    std::shared_ptr<Io::Mouse> mouse = nullptr;
    std::unordered_set<PlatformKey> _heldGamepadKeys;
    bool _closing = false;
};
