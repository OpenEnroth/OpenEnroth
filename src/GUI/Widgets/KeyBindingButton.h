#pragma once

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/ListWidget.h"

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/Signal.h"

/**
 * Button of a key binding. While it waits for a key it has the focus and takes the next key that's pressed, whichever
 * it is.
 */
class KeyBindingButton : public Button {
 public:
    void waitForKey();

    /**
     * @return                          Key that was pressed last while the button waited.
     */
    [[nodiscard]] PlatformKey key() const {
        return _key;
    }

    /**
     * @return                          Signal emitted when the key was pressed.
     */
    [[nodiscard]] SignalView<> &keyChosen() {
        return _keyChosen;
    }

 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

 private:
    bool _waiting = false;
    PlatformKey _key = PlatformKey::KEY_NONE;
    Signal<> _keyChosen;
};
