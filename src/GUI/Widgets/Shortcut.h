#pragma once

#include <initializer_list>
#include <span>
#include <vector>

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Io/InputEnums.h"

class Widget;
struct WidgetKeyEvent;

/**
 * Where a shortcut acts, as `Qt::ShortcutContext`.
 */
enum class ShortcutContext {
    SHORTCUT_WINDOW,        // In its window, unless a modal window is over it, as `Qt::WindowShortcut`.
    SHORTCUT_APPLICATION,   // In its window also under a modal window, for a key that acts wherever the window is shown.
};
using enum ShortcutContext;

/**
 * Keys that act in a window wherever its focus is, as Qt's `QShortcut`. The keys are those of input actions, so that
 * the key bindings choose them. A shortcut of a widget acts while the widget is shown and enabled, and its window finds
 * it among its widgets' `Widget::shortcuts()`. A shortcut without a widget belongs to a window that lists it itself.
 * When one key is bound to two shortcuts of a window, neither acts, as in Qt.
 */
class Shortcut : public SignalEndpoint {
 public:
    /**
     * @param parent                    Widget the shortcut belongs to, or null for a shortcut of a whole window.
     */
    explicit Shortcut(Widget *parent = nullptr);
    virtual ~Shortcut() override;

    [[nodiscard]] Widget *parentWidget() const {
        return _parent;
    }

    /**
     * @param actions                   Actions whose keys activate the shortcut, as `QAction::setShortcuts()`.
     */
    void setActions(std::initializer_list<InputAction> actions) {
        _actions = actions;
    }

    [[nodiscard]] std::span<const InputAction> actions() const {
        return _actions;
    }

    void setContext(ShortcutContext context) {
        _context = context;
    }

    [[nodiscard]] ShortcutContext context() const {
        return _context;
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
     * @return                          Whether the shortcut can act: it has no widget, or its widget is shown and
     *                                  enabled.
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
     * Emits `activated()`. Whoever gives the keys to the windows calls it for the shortcut a key activates.
     */
    void activate() {
        _activated.emit();
    }

 private:
    friend class Widget;

    Widget *_parent = nullptr;
    std::vector<InputAction> _actions;
    ShortcutContext _context = SHORTCUT_WINDOW;
    bool _autoRepeat = true;
    Signal<> _activated{this};
};
