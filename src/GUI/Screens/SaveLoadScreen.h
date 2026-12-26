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
#include "GUI/Toolkit/WheelNotches.h"
#include "GUI/Widgets/SaveSlotListWidget.h"

#include "MenuScreen.h"

struct SavegameSlot {
    std::string fileName;
    SaveGameHeader header;
    std::shared_ptr<GraphicsImage> thumbnail;
};

/**
 * Save or load menu. Over the game it's in the middle of the 3D view, in the main menu the load menu is in its frame
 * in the middle of the window. Up and down select a slot, and Enter presses the menu's Save or Load button.
 */
class SaveLoadScreen : public MenuScreen {
 public:
    /**
     * @param type                      `SCREEN_SAVEGAME` or `SCREEN_LOADGAME`.
     * @param inGame                    Whether the menu is over the game, or the main menu's load menu.
     */
    SaveLoadScreen(ScreenType type, bool inGame);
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

    /**
     * @param name                      New name of the selected slot, and of the save made in it.
     */
    void setSelectedSlotName(std::string_view name);

    /**
     * @return                          Index of the save in the top row of the list.
     */
    [[nodiscard]] int scrollPosition() const {
        return _slotList.scrollPosition();
    }

    virtual void updateWidgets() override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 protected:
    static constexpr Pointi SLOT_LIST_POSITION = {13, 190}; // In the dialog.

    /**
     * Shows the slots, and selects the last loaded save, see `Engine::_lastLoadedSaveFileName`, or the first slot when
     * that save isn't there.
     *
     * @param slots                     Slots in display order.
     */
    void setSlots(std::vector<SavegameSlot> slots);

 protected:
    CanvasWidget _dialog;
    SaveSlotListWidget _slotList; // With an item for each of `slots()`.
    Button _saveLoad;

 private:
    std::vector<SavegameSlot> _slots;
    WheelNotches _wheelNotches;
    ImageWidget _title;
    Button _cancel;
    ImageWidget _thumbnail;
    Label _location;
    Label _time;

    CanvasWidget _mainMenuFrame; // In the main menu.
};

/**
 * @return                              Currently open save/load menu. Should only be called when one is open.
 */
SaveLoadScreen *saveLoadMenu();

/**
 * @return                              Slots to show in the load menu - the saves from the saves folder that
 *                                      `readSaveGameLite()` can read, sorted by display name with file name as a
 *                                      tie-breaker.
 */
[[nodiscard]] std::vector<SavegameSlot> loadMenuSlots();
