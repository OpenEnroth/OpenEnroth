#pragma once

#include <initializer_list>
#include <vector>

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Io/InputEnums.h"

class Widget;

/**
 * Keys of a widget that act while it's live, wherever the focus is, see `Widget::isLive()` and `Gui::event()`. The
 * keys are those of input actions, so that the key bindings choose them. When one key is bound to two live shortcuts,
 * the first one acts, unless it yields to the other, see `yieldTo()`.
 */
class Shortcut : public SignalEndpoint {
 public:
    /**
     * @param parent                    Widget the shortcut belongs to, has to outlive it.
     */
    explicit Shortcut(Widget *parent);
    virtual ~Shortcut() override;

    /**
     * @return                          Widget the shortcut belongs to.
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
     * @param repeats                   Whether the shortcut acts again while its key is held, as with
     *                                  `QShortcut::setAutoRepeat()`. It doesn't by default.
     */
    void setAutoRepeat(bool repeats) {
        _autoRepeat = repeats;
    }

    [[nodiscard]] bool isAutoRepeat() const {
        return _autoRepeat;
    }

    /**
     * @param key                       Key that is pressed.
     * @return                          Whether the key is bound to one of the shortcut's actions, and to none that it
     *                                  yields to.
     */
    [[nodiscard]] bool matches(PlatformKey key) const;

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
    std::vector<InputAction> _actions;
    std::vector<InputAction> _strongerActions; // That the shortcut yields to.
    bool _autoRepeat = false;
    Signal<> _activated{this};
};
