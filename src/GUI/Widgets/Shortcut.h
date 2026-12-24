#pragma once

#include <initializer_list>
#include <span>
#include <vector>

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Io/InputEnums.h"

class Widget;

/**
 * Keys of a widget that act while it's live, wherever the focus is, see `Gui::isLive()` and `Gui::event()`. The keys are
 * those of input actions, so that the key bindings choose them.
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
     * @param actions                   Actions whose keys activate the shortcut, as `QAction::setShortcuts()`, or none.
     */
    void setActions(std::initializer_list<InputAction> actions) {
        _actions = actions;
    }

    [[nodiscard]] std::span<const InputAction> actions() const {
        return _actions;
    }

    /**
     * @param repeat                    Whether the shortcut acts again while its key is held, as with
     *                                  `QShortcut::setAutoRepeat()`. It doesn't by default.
     */
    void setRepeat(bool repeat) {
        _repeat = repeat;
    }

    [[nodiscard]] bool isRepeat() const {
        return _repeat;
    }

    /**
     * @param key                       Key that is pressed.
     * @return                          Whether the key is bound to one of the shortcut's actions.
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
    bool _repeat = false;
    Signal<> _activated{this};
};
