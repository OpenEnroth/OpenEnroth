#pragma once

#include <memory>
#include <vector>

#include "GUI/Widgets/Shortcut.h"

#include "Library/Signals/SignalEndpoint.h"

class Widget;

/**
 * What the party does in the 3D world at the press of a key, like an attack. A screen over the world blocks them, see
 * `Gui::isLive()`. The keys that act for as long as they're held are in `KeyboardInputHandler`.
 */
class WorldHotkeys : public SignalEndpoint {
 public:
    /**
     * @param world                     Widget that shows the world, has to outlive the hotkeys.
     */
    explicit WorldHotkeys(Widget *world);
    virtual ~WorldHotkeys() override;

 private:
    std::vector<std::unique_ptr<Shortcut>> _hotkeys;
};
