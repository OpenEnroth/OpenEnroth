#pragma once

#include <array>
#include <cassert>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/SaveLoad.h"
#include "Engine/Graphics/Image.h"

#include "GUI/GUIEnums.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/Widgets/ScrollBar.h"
#include "GUI/Widgets/ScrollPanel.h"

struct SavegameSlot {
    std::string fileName;
    SaveGameHeader header;
    std::shared_ptr<GraphicsImage> thumbnail;
};

/**
 * Save or load menu. Over the game it's in the middle of the 3D view, in the main menu the load menu is in its frame
 * in the middle of the window.
 */
class GUIWindow_SaveLoad : public GameScreenOverlay {
 public:
    /**
     * @param type                      Type of the window.
     * @param inGame                    Whether the menu is over the game, or the main menu's load menu.
     */
    GUIWindow_SaveLoad(WindowType type, bool inGame);
    virtual ~GUIWindow_SaveLoad() override;

    virtual Gui *gui() override;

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
     * Handles a click on one of the visible slot rows. A single click selects the slot, and a double click on
     * the selected slot acts on it - loading it in the load menu, renaming it in the save menu.
     *
     * @param slotIndex             Index of the clicked row in the visible part of the list, in [0, 7).
     * @param isDoubleClick         Whether this click is the second click of a double click.
     */
    virtual void slotClicked(int slotIndex, bool isDoubleClick) = 0;

    void upArrowPressed();
    void downArrowPressed();

    /**
     * @param position                  Scroll position the scroll bar was clicked at.
     */
    void scrollTo(int position);

    /**
     * @return                          Index of the save in the top row of the list.
     */
    [[nodiscard]] int scrollPosition() const {
        return _scrollPosition;
    }

    virtual void Update() override;

 protected:
    void preselectSlot(std::string_view fileName); // Selects & scrolls to the slot for the given file. No-op if there's no such slot.

    /**
     * Draws the menu with "Reading..." in the list, for the frame in which the saves are read.
     */
    void showReading();

 protected:
    std::vector<SavegameSlot> _slots;
    int _selectedSlot = 0;
    int _scrollPosition = 0;

 private:
    void updateWidgets();

 private:
    ScrollPanel _dialog; // The mouse wheel anywhere over it scrolls the list.
    Picture _title;
    std::array<Button, 7> _slotButtons;
    std::array<Label, 7> _slotNames;
    Button _saveLoad;
    Button _cancel;
    Button _up;
    Button _down;
    ScrollBar _scrollBar;
    Picture _thumbnail;
    Label _location;
    Label _time;
    Label _reading;

    std::unique_ptr<Gui> _mainMenuGui; // In the main menu.
    CanvasPanel _mainMenuFrame;
};

class GUIWindow_Save : public GUIWindow_SaveLoad {
 public:
    GUIWindow_Save();

    virtual void slotClicked(int slotIndex, bool isDoubleClick) override;
};

class GUIWindow_Load : public GUIWindow_SaveLoad {
 public:
    explicit GUIWindow_Load(bool ingame);

    virtual void slotClicked(int slotIndex, bool isDoubleClick) override;

    void quickLoad();
};

/**
 * @return                      Currently open save/load menu. Should only be called when one is open.
 */
GUIWindow_SaveLoad *saveLoadMenu();
