#pragma once

#include <cassert>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/SaveLoad.h"
#include "Engine/Graphics/Image.h"

#include "Library/Signals/Signal.h"

#include "GUI/GUIEnums.h"
#include "GUI/UI/SaveSlotList.h"
#include "GUI/UI/UIGame.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/LineEdit.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/Widgets/WheelNotches.h"

struct SavegameSlot {
    std::string fileName;
    SaveGameHeader header;
    std::shared_ptr<GraphicsImage> thumbnail;
};

enum class SaveLoadMenuType {
    SAVE_MENU,
    LOAD_MENU,
};
using enum SaveLoadMenuType;

/**
 * Save or load menu. Over the game it's in the middle of the 3D view, in the main menu the load menu is in its frame
 * in the middle of the window. Up and down select a slot, and Enter presses the menu's Save or Load button.
 */
class GUIWindow_SaveLoad : public GameMenuPage {
 public:
    /**
     * @param type                      Which of the two menus it is.
     * @param inGame                    Whether the menu is over the game, or the main menu's load menu.
     */
    GUIWindow_SaveLoad(SaveLoadMenuType type, bool inGame);
    virtual ~GUIWindow_SaveLoad() override;

    /**
     * @return                      Slots shown in this menu, in display order.
     */
    [[nodiscard]] const std::vector<SavegameSlot> &slots() const {
        return _slots;
    }

    /**
     * @return                      Whether a slot is selected. False only for a load menu with no saves to show.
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
    /**
     * Shows the slots, and selects the last loaded save, see `Engine::_lastLoadedSaveFileName`, or the first slot when
     * that save isn't there.
     *
     * @param slots                     Slots in display order.
     */
    void setSlots(std::vector<SavegameSlot> slots);

    /**
     * Draws the menu over the last frame, with "Reading..." in the list, for the frame in which the saves are read.
     */
    void showReading();

 protected:
    CanvasPanel _dialog;
    SaveSlotList _slotList; // With an item for each of `slots()`.
    Button _saveLoad;

 private:
    std::vector<SavegameSlot> _slots;
    WheelNotches _wheelNotches;
    Picture _title;
    Button _cancel;
    Picture _thumbnail;
    Label _location;
    Label _time;
    Label _reading;

    CanvasPanel _mainMenuFrame; // In the main menu.
};

class GUIWindow_Save : public GUIWindow_SaveLoad {
 public:
    GUIWindow_Save();

    /**
     * @return                          Signal with the file name and the title of the save to write, for each click on
     *                                  Save once the save has a name. The file name of a new save is empty. Whoever
     *                                  opens the menu does the saving.
     */
    [[nodiscard]] SignalView<std::string, std::string> saveChosen() {
        return _saveChosen.view();
    }

    virtual void updateWidgets() override;

 private:
    /**
     * Emits `saveChosen()`, or starts typing the name that a new save doesn't have yet.
     */
    void save();

    /**
     * Starts typing the name of the selected save.
     *
     * @param name                      Name to start with.
     */
    void editName(std::string name);

    /**
     * Gives the selected save the typed name. A save needs one, so an empty name is typed on instead.
     *
     * @return                          Whether the save has its name.
     */
    bool acceptName();

 private:
    LineEdit _nameEdit; // Over the selected save's name in the list.
    bool _isEditingName = false;
    Signal<std::string, std::string> _saveChosen{this};
};

class GUIWindow_Load : public GUIWindow_SaveLoad {
 public:
    explicit GUIWindow_Load(bool ingame);

    /**
     * Emits `closeRequested()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal with the file name of the save to load, for each click on Load with a
     *                                  save selected. Whoever opens the menu does the loading.
     */
    [[nodiscard]] SignalView<std::string> loadChosen() {
        return _loadChosen.view();
    }

    /**
     * @return                          Signal for Escape and for Cancel. Whoever opens the menu closes it.
     */
    [[nodiscard]] SignalView<> closeRequested() {
        return _closeRequested.view();
    }

    /**
     * Selects the quick save and clicks Load, or plays the error sound when it isn't in the list.
     */
    void quickLoad();

 private:
    Signal<std::string> _loadChosen{this};
    Signal<> _closeRequested{this};
};

/**
 * @return                      Currently open save/load menu. Should only be called when one is open.
 */
GUIWindow_SaveLoad *saveLoadMenu();
