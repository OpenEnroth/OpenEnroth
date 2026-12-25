#pragma once

#include <initializer_list>
#include <span>
#include <vector>

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "KeyLookup.h"

class Widget;

/**
 * Keys of a widget that act while it's live, wherever the focus is, see `Gui::isLive()` and `Gui::event()`. The keys
 * are those bound to its actions, see `KeyLookup`.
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
    void setActions(std::initializer_list<ActionId> actions) {
        _actions = actions;
    }

    [[nodiscard]] std::span<const ActionId> actions() const {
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
     * @param fallback                  Whether the shortcut leaves a key to the other live shortcuts that have it. That
     *                                  isn't a clash then, see `Gui::event()`. It doesn't by default.
     */
    void setFallback(bool fallback) {
        _fallback = fallback;
    }

    [[nodiscard]] bool isFallback() const {
        return _fallback;
    }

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
    std::vector<ActionId> _actions;
    bool _repeat = false;
    bool _fallback = false;
    Signal<> _activated;
};
