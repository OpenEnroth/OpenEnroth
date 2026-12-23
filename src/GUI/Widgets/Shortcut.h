#pragma once

#include <initializer_list>
#include <vector>

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Io/InputEnums.h"

class Widget;
class WidgetWindow;
struct WidgetKeyEvent;

/**
 * What activates a shortcut again while its key is held.
 */
enum class ShortcutRepeat {
    SHORTCUT_REPEAT_NONE,   // Nothing does.
    SHORTCUT_REPEAT_SYSTEM, // The presses that the player's system repeats, of the key pressed last and at the system's rate.
    SHORTCUT_REPEAT_HELD,   // The game while the key is held, whatever else is pressed, see `Gui::repeatHeldKey()`.
};
using enum ShortcutRepeat;

/**
 * Keys of a widget or a window that act wherever the focus is, as Qt's `QShortcut`. The keys are those of input
 * actions, so that the key bindings choose them. A shortcut acts while its widget is shown and enabled and no modal
 * window is over its window, also when that isn't the active window, unlike with `Qt::WindowShortcut`: a key goes down
 * the windows until one has a shortcut for it, see `Gui::keyPress()`. When one key is bound to two shortcuts of a
 * window, neither acts, as in Qt, unless one of them yields to the other, see `yieldTo()`.
 */
class Shortcut : public SignalEndpoint {
 public:
    /**
     * @param parent                    Widget the shortcut belongs to, has to outlive it.
     */
    explicit Shortcut(Widget *parent);

    /**
     * @param window                    Window the shortcut belongs to, has to outlive it.
     */
    explicit Shortcut(WidgetWindow *window);
    virtual ~Shortcut() override;

    /**
     * @return                          Widget the shortcut belongs to, or null for a window's shortcut.
     */
    [[nodiscard]] const Widget *parent() const {
        return _parent;
    }

    /**
     * @param actions                   Actions whose keys activate the shortcut, as `QAction::setShortcuts()`.
     */
    void setActions(std::initializer_list<InputAction> actions) {
        _actions = actions;
    }

    /**
     * Leaves the keys that the player bound to other actions too to the shortcuts of those.
     *
     * @param actions                   Actions whose keys don't activate the shortcut.
     */
    void yieldTo(std::initializer_list<InputAction> actions) {
        _strongerActions = actions;
    }

    /**
     * @param repeat                    What activates the shortcut again while its key is held. The system's presses do
     *                                  by default, as in Qt, see `QShortcut::setAutoRepeat()`.
     */
    void setRepeat(ShortcutRepeat repeat) {
        _repeat = repeat;
    }

    [[nodiscard]] ShortcutRepeat repeat() const {
        return _repeat;
    }

    /**
     * @param event                     The press.
     * @return                          Whether the key is bound to one of the shortcut's actions, and to none that it
     *                                  yields to.
     */
    [[nodiscard]] bool matches(const WidgetKeyEvent &event) const;

    /**
     * @return                          Whether the shortcut's widget is shown and enabled. A window's shortcut always
     *                                  is.
     */
    [[nodiscard]] bool isEnabled() const;

    /**
     * @return                          Signal emitted at once when a key activates the shortcut, as
     *                                  `QShortcut::activated()`.
     */
    [[nodiscard]] SignalView<> activated() {
        return _activated.view();
    }

    /**
     * Emits `activated()`.
     */
    void activate() {
        _activated.emit();
    }

 private:
    Widget *_parent = nullptr;
    WidgetWindow *_window = nullptr; // For a window's shortcut, which has no `_parent`.
    std::vector<InputAction> _actions;
    std::vector<InputAction> _strongerActions; // That the shortcut yields to.
    ShortcutRepeat _repeat = SHORTCUT_REPEAT_SYSTEM;
    Signal<> _activated{this};
};
