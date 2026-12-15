#pragma once

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"

/**
 * A chest over the 3D view, which the active character's inventory can replace, with the exit button over the four
 * buttons of the right column.
 */
class GUIWindow_Chest : public GameScreenOverlay {
 public:
    explicit GUIWindow_Chest(int chestId);
    virtual ~GUIWindow_Chest() override;

    virtual void Update() override;

    int chestId() const {
        return _chestId;
    }

 private:
    int _chestId = 0;
    Button _items;
    Button _exit;
};
