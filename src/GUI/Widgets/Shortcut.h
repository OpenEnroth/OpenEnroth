#pragma once

#include <initializer_list>
#include <vector>

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Io/InputEnums.h"

class Widget;
struct WidgetKeyEvent;

/**
 * Keys of a widget that act wherever the focus is, as Qt's `QShortcut`. The keys are those of input actions, so that
 * the key bindings choose them. A shortcut acts while its widget is shown and enabled and no modal window is over the
 * widget's window, also when that isn't the active window, unlike with `Qt::WindowShortcut`: a key goes down the
 * windows until one has a shortcut for it, see `Gui::keyPress()`. When one key is bound to two shortcuts of a window,
 * neither acts, as in Qt, unless the player chose the key for one of them.
 */
class Shortcut : public SignalEndpoint {
 public:
    /**
     * @param parent                    Widget the shortcut belongs to, has to outlive it.
     */
    explicit Shortcut(Widget *parent);
    virtual ~Shortcut() override;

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
     * @param autoRepeat                Whether a held key activates the shortcut again each time the press repeats, as
     *                                  `QShortcut::setAutoRepeat()`. It does by default.
     */
    void setAutoRepeat(bool autoRepeat) {
        _autoRepeat = autoRepeat;
    }

    [[nodiscard]] bool autoRepeat() const {
        return _autoRepeat;
    }

    /**
     * @param event                     The press.
     * @return                          Whether the key is bound to one of the shortcut's actions.
     */
    [[nodiscard]] bool matches(const WidgetKeyEvent &event) const;

    /**
     * @param event                     The press.
     * @return                          Whether the key is bound to one of the shortcut's actions that the key menu
     *                                  shows, see `allConfigurableInputActions()`.
     */
    [[nodiscard]] bool matchesConfigurable(const WidgetKeyEvent &event) const;

    /**
     * @return                          Whether the shortcut's widget is shown and enabled.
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
    std::vector<InputAction> _actions;
    bool _autoRepeat = true;
    Signal<> _activated{this};
};
