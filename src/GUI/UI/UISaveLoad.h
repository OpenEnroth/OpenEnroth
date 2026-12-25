#pragma once

#include <cassert>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/SaveLoad.h"
#include "Engine/Graphics/Image.h"

#include "GUI/GUIWindow.h"

struct SavegameSlot {
    std::string fileName;
    SaveGameHeader header;
    std::unique_ptr<GraphicsImage> thumbnail;
    bool isCorrupted = false; // Some damage shows only when the save is loaded, so this can change later.
};

class GUIWindow_SaveLoad : public GUIWindow {
 public:
    GUIWindow_SaveLoad(WindowType type, Pointi position, Sizei dimensions);
    virtual ~GUIWindow_SaveLoad();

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
        return _selectedSlot < std::ssize(_slots);
    }

    [[nodiscard]] const SavegameSlot &selectedSlot() const {
        assert(hasSelectedSlot());
        return _slots[_selectedSlot];
    }

    void setSelectedSlotName(std::string_view name) {
        assert(hasSelectedSlot());
        _slots[_selectedSlot].header.name = name;
    }

    /**
     * Loads the save in the selected slot. If that fails, the menu shows that the save is corrupted.
     *
     * @return                          Whether the save was loaded. False if no slot is selected.
     */
    bool loadSelectedSlot();

    /**
     * Handles a click on one of the visible slot rows. A single click selects the slot, and a double click with
     * both clicks on the slot acts on it - loading it in the load menu, renaming it in the save menu.
     *
     * @param slotIndex             Index of the clicked row in the visible part of the list, in [0, 7).
     * @param isDoubleClick         Whether this click is the second click of a double click. The first one can be
     *                              anywhere.
     */
    virtual void slotClicked(int slotIndex, bool isDoubleClick) = 0;

    void scrollUp();
    void scrollDown();
    void scrollWithMouse(Pointi mousePos);

 protected:
    void preselectSlot(std::string_view fileName); // Selects & scrolls to the slot for the given file. No-op if there's no such slot.
    void drawSaveLoad();

 protected:
    std::vector<SavegameSlot> _slots;
    int _selectedSlot = 0;
    int _scrollPosition = 0;
    int _clickedSlot = -1; // Slot clicked last, -1 if none was since the menu opened or scrolled.
};

class GUIWindow_Save : public GUIWindow_SaveLoad {
 public:
    GUIWindow_Save();

    virtual void Update() override;

    virtual void slotClicked(int slotIndex, bool isDoubleClick) override;

 protected:
    std::shared_ptr<GraphicsImage> saveload_ui_save_up;
    std::shared_ptr<GraphicsImage> saveload_ui_loadsave;
    std::shared_ptr<GraphicsImage> saveload_ui_saveu;
    std::shared_ptr<GraphicsImage> saveload_ui_x_u;
};

class GUIWindow_Load : public GUIWindow_SaveLoad {
 public:
    explicit GUIWindow_Load(bool ingame);

    virtual void Update() override;

    virtual void slotClicked(int slotIndex, bool isDoubleClick) override;
    void loadButtonPressed();
    void downArrowPressed();
    void upArrowPressed();
    void cancelButtonPressed();
    void quickLoad();

 protected:
    std::shared_ptr<GraphicsImage> main_menu_background;

    std::shared_ptr<GraphicsImage> saveload_ui_load_up;
    std::shared_ptr<GraphicsImage> saveload_ui_loadsave;
    std::shared_ptr<GraphicsImage> saveload_ui_loadu;
    std::shared_ptr<GraphicsImage> saveload_ui_x_u;
};

/**
 * @return                      Currently open save/load menu. Should only be called when one is open.
 */
GUIWindow_SaveLoad *saveLoadMenu();
