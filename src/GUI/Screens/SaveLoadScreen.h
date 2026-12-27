#pragma once

#include <cassert>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/Graphics/Image.h"
#include "Engine/SaveLoad.h"

#include "GUI/GUIEnums.h"
#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Widgets/SaveSlotListWidget.h"

#include "MenuScreen.h"

struct SavegameSlot {
    std::string fileName;
    SaveGameHeader header;
    std::shared_ptr<GraphicsImage> thumbnail;
    bool isCorrupted = false; // The save can't be loaded.
};

/**
 * Save or load menu. Over the game it's in the middle of the 3D view, in the main menu the load menu is in its frame
 * in the middle of the window. Up and down select a slot, and Enter presses the menu's Save or Load button.
 */
class SaveLoadScreen : public MenuScreen {
 public:
    /**
     * @param type                      `SCREEN_SAVEGAME` or `SCREEN_LOADGAME`.
     * @param place                     Where the menu is. Alone it's the main menu's load menu.
     */
    SaveLoadScreen(ScreenType type, MenuPlace place);
    virtual ~SaveLoadScreen() override;

    /**
     * @return                          Slots shown in this menu, in display order.
     */
    [[nodiscard]] const std::vector<SavegameSlot> &slots() const {
        return _slots;
    }

    /**
     * @return                          Whether a slot is selected. False only for a load menu that shows no saves, or
     *                                  is still reading them.
     */
    [[nodiscard]] bool hasSelectedSlot() const {
        return _slotList.currentIndex() >= 0;
    }

    [[nodiscard]] const SavegameSlot &selectedSlot() const {
        assert(hasSelectedSlot());
        return _slots[_slotList.currentIndex()];
    }

    virtual void updateWidgets() override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 protected:
    /**
     * Shows the slots, and selects the last loaded save, see `Engine::_lastLoadedSaveFileName`, or the first slot when
     * that save isn't there.
     *
     * @param slots                     Slots in display order.
     */
    void setSlots(std::vector<SavegameSlot> slots);

    /**
     * Selects the slot of a save, and scrolls to it.
     *
     * @param fileName                  Name of the save file.
     * @return                          Whether there's a slot for it. Nothing changes if there's none.
     */
    bool selectSlot(std::string_view fileName);

    /**
     * Checks the selected save, see `canLoadGame()`. Plays the error sound and marks the slot as corrupted if the save
     * can't be loaded.
     *
     * @return                          Whether the save can be loaded. Without a selected slot there's none.
     */
    bool checkSelectedSlot();

 protected:
    CanvasWidget _dialog;
    SaveSlotListWidget _slotList; // With an item for each of `slots()`.
    Button _saveLoad;

 private:
    std::vector<SavegameSlot> _slots;
    ImageWidget _title;
    Button _cancel;
    ImageWidget _thumbnail;
    Label _location;
    Label _time;
    Label _corrupted; // Instead of the picture, the map and the time.

    CanvasWidget _mainMenuFrame; // In the main menu.
};

/**
 * @return                              Save or load menu that's open on top of everything, or null if none is.
 */
SaveLoadScreen *saveLoadMenu();

/**
 * @return                              Slots to show in the load menu - all saves from the saves folder, sorted by
 *                                      display name with file name as a tie-breaker.
 */
[[nodiscard]] std::vector<SavegameSlot> loadMenuSlots();
