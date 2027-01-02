#include "SaveGameScreen.h"

#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"

#include "Utility/String/Ascii.h"

#include "SaveLoadScreen.h"

/**
 * @return                              Slots to show in the save menu - a new save slot first, then the saves.
 *                                      Autosave & quicksaves are loadable, but shouldn't be manually saved over, so
 *                                      they are not shown.
 */
static std::vector<SavegameSlot> saveMenuSlots() {
    std::vector<SavegameSlot> result = loadMenuSlots();
    std::erase_if(result, [](const SavegameSlot &slot) {
        return ascii::noCaseEquals(slot.fileName, autosaveFileName) ||
               ascii::noCaseStartsWith(slot.fileName, quickSaveFileNamePrefix);
    });
    result.insert(result.begin(), SavegameSlot()); // New save slot goes first.
    return result;
}

SaveGameScreen::SaveGameScreen() : SaveLoadScreen(SCREEN_SAVEGAME, MENU_OVER_GAME) {
    // The currently loaded save is selected, so that just clicking the save button saves over it. There might be none,
    // e.g. when playing a new game. Then it's the new save slot, which is shown first.
    setSlots(saveMenuSlots());

    _nameEdit.setId("SaveMenu_Name");
    _nameEdit.setFont(assets->pFontSmallnum.get());
    _nameEdit.setColor(colorTable.LaserLemon);
    _nameEdit.setMaxLength(19);
    _nameEdit.setTruncated(true);
    _nameEdit.setFixedWidth(175);
    _slotList.setEditor(&_nameEdit);
    _nameEdit.accepted().connect(this, [this] { _saveLoad.click(); });
    _nameEdit.cancelled().connect(this, &SaveGameScreen::escape);

    _slotList.entryDoubleClicked().connect(this, [this] { editName(selectedSlot().fileName.empty() ? std::string() : selectedSlot().header.name); });
    _saveLoad.clicked().connect(this, &SaveGameScreen::save);
    updateWidgets();
}

void SaveGameScreen::save() {
    std::string name = _slotList.isEditing() ? _nameEdit.text() : selectedSlot().header.name;
    if (!name.empty()) {
        _saveChosen.emit(selectedSlot().fileName, name);
    } else if (_slotList.isEditing()) {
        _slotList.showCurrent(SCROLL_JUMP); // The player can have scrolled the empty field out of the list.
    } else {
        editName("");
    }
}

void SaveGameScreen::editName(std::string name) {
    _slotList.showCurrent(SCROLL_JUMP); // The field takes no keys while it's out of the list.
    _slotList.setEditing(true);
    _nameEdit.startEdit(std::move(name));
}
