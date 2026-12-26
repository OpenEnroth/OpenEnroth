#pragma once

#include <array>
#include <unordered_map>
#include <unordered_set>

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Toolkit/ListWidget.h"
#include "GUI/Toolkit/WheelNotches.h"
#include "GUI/Widgets/KeyBindingButton.h"

#include "Io/InputEnums.h"

#include "Library/Platform/Interface/PlatformEnums.h"

#include "MenuScreen.h"

/**
 * The key bindings, on two pages.
 */
class KeyBindingsScreen : public MenuScreen {
 public:
    KeyBindingsScreen();
    virtual ~KeyBindingsScreen() override;

    virtual void updateWidgets() override;

    /**
     * Applies the bindings and goes back to the Esc menu, or refuses with an error sound while two actions share a
     * key.
     */
    virtual void escape() override;

    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    static constexpr int ROWS = 7; // Bindings in each of the two columns of a page.

    /**
     * @param page                      Page of bindings to show, 0 or 1.
     */
    void showPage(int page);

    /**
     * Starts listening for the key of a binding, or refuses while another one listens.
     *
     * @param index                     Index of the binding on the page.
     */
    void changeKey(int index);

    /**
     * Binds the key to the action that waited for it.
     *
     * @param key                       Key that the player pressed.
     */
    void bindKey(PlatformKey key);

    [[nodiscard]] Color keyColor(InputAction action) const;

 private:
    int _page = 0;
    InputAction _waitingAction = INPUT_ACTION_INVALID; // Whose key is being chosen.
    std::unordered_map<InputAction, PlatformKey> _keyMap; // Applied by `escape()` and the Default button.
    std::unordered_set<InputAction> _conflicts; // Actions that share a key.
    WheelNotches _wheelNotches;
    Button _return;
    Button _page1;
    Button _page2;
    Button _default;
    Button _options;
    GridWidget _table; // Two halves, each with a column for the actions and one for their keys.
    std::array<KeyBindingButton, 2 * ROWS> _keys;
    std::array<Label, 2 * ROWS> _actionNames;
    std::array<Label, 2 * ROWS> _keyNames;
};
