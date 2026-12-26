#include "SaveGameScreen.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"

#include "Media/Audio/AudioPlayer.h"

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

SaveGameScreen::SaveGameScreen() : SaveLoadScreen(SCREEN_SAVEGAME, true) {
    // The currently loaded save is selected, so that just clicking the save button saves over it. There might be none,
    // e.g. when playing a new game. Then it's the new save slot, which is shown first.
    setSlots(saveMenuSlots());

    _nameEdit.setId("SaveMenu_Name");
    _nameEdit.setFont(assets->pFontSmallnum.get());
    _nameEdit.setColor(colorTable.LaserLemon);
    _nameEdit.setMaxLength(19);
    _nameEdit.setTruncated(true);
    _nameEdit.setFixedWidth(175);
    _dialog.addChild(&_nameEdit, {0, 0});
    _nameEdit.accepted().connect(this, [this] {
        if (acceptName())
            _saveLoad.click();
    });
    _nameEdit.cancelled().connect(this, &SaveGameScreen::escape);

    _slotList.rowClicked().connect(this, [this] { _isEditingName = false; });
    _slotList.currentIndexChanged().connect(this, [this] { _isEditingName = false; });
    _slotList.slotDoubleClicked().connect(this, [this] { editName(selectedSlot().fileName.empty() ? std::string() : selectedSlot().header.name); });
    _saveLoad.clicked().connect(this, &SaveGameScreen::save);
    updateWidgets();
}

void SaveGameScreen::save() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (_isEditingName) {
        if (!acceptName())
            return;
    } else if (selectedSlot().fileName.empty() && selectedSlot().header.name.empty()) {
        // Don't just save into the new save slot, ask for the save name first.
        editName("");
        return;
    }
    _saveChosen.emit(selectedSlot().fileName, selectedSlot().header.name);
}

void SaveGameScreen::updateWidgets() {
    std::optional<Pointi> namePosition = _slotList.currentNamePosition();
    if (namePosition)
        _dialog.moveChild(&_nameEdit, SLOT_LIST_POSITION + *namePosition);
    _nameEdit.setVisible(_isEditingName && namePosition);
    _slotList.setCurrentNameVisible(!_nameEdit.isVisible());
    SaveLoadScreen::updateWidgets();
}

void SaveGameScreen::editName(std::string name) {
    _isEditingName = true;
    _slotList.showCurrent();
    _nameEdit.startEdit(std::move(name));
    updateWidgets(); // Puts the field over the slot's name.
}

bool SaveGameScreen::acceptName() {
    if (_nameEdit.text().empty())
        return false;
    setSelectedSlotName(_nameEdit.text());
    _isEditingName = false;
    return true;
}
