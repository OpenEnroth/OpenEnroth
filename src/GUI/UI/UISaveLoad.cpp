#include "GUI/UI/UISaveLoad.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Snapshots/CompositeSnapshots.h"

#include "Media/Audio/AudioPlayer.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UIGame.h"

#include "Library/Image/Pcx.h"
#include "Library/Logger/Logger.h"
#include "Library/Snapshots/SnapshotSerialization.h"

#include "Utility/String/Ascii.h"
#include "Utility/Exception.h"

/**
 * @return                          Slots to show in the load menu - all saves from the saves folder, sorted by
 *                                  display name with file name as a tie-breaker.
 */
static std::vector<SavegameSlot> loadMenuSlots() {
    std::vector<SavegameSlot> result;

    if (!ufs->exists("saves"))
        return result;

    for (const auto &entry : ufs->ls("saves")) {
        if (entry.type != FILE_REGULAR || !entry.name.ends_with(".mm7"))
            continue;

        SavegameSlot slot;
        slot.fileName = entry.name;

        SaveGameLite save;
        try {
            deserialize(ufs->read(fmt::format("saves/{}", entry.name)), &save, tags::via<SaveGameLite_MM7>);
        } catch (const std::exception &e) {
            MM_WARNING("Couldn't load savegame '{}': {}", entry.name, e.what()); // Don't list unreadable saves.
            continue;
        }
        slot.header = save.header;

        // Show autosave & quicksave titles in the current language - the stored titles are in whatever language
        // was active when the save was made.
        if (ascii::noCaseEquals(slot.fileName, autosaveFileName)) {
            slot.header.name = localization->str(LSTR_AUTOSAVE);
        } else if (ascii::noCaseStartsWith(slot.fileName, quickSaveFileNamePrefix)) {
            slot.header.name = localization->str(LSTR_QUICKSAVE);
        }

        if (slot.header.name.empty()) // Foreign saves with blank titles - fall back to the file name.
            slot.header.name = slot.fileName.substr(0, slot.fileName.size() - 4);

        try {
            slot.thumbnail = GraphicsImage::Create(pcx::decode(save.thumbnail)); // TODO(captainurist): lazy-load.

            if (slot.thumbnail->width() == 0)
                slot.thumbnail = nullptr;
        } catch (const Exception &e) {
            MM_DEBUG("Savegame thumbnail exception: {}", e.what()); // swallow it - bad pcx thumbnail is fine
            slot.thumbnail = nullptr;
        }

        result.push_back(std::move(slot));
    }

    std::ranges::sort(result, [](const SavegameSlot &l, const SavegameSlot &r) {
        if (int result = ascii::noCaseCompare(l.header.name, r.header.name))
            return result < 0;
        return l.fileName < r.fileName;
    });
    return result;
}

/**
 * @return                          Slots to show in the save menu - a new save slot first, then the saves. Autosave
 *                                  & quicksaves are loadable, but shouldn't be manually saved over, so they are
 *                                  not shown.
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

static constexpr Pointi SLOT_LIST_POSITION = {13, 190}; // In the dialog.

GUIWindow_SaveLoad *saveLoadMenu() {
    assert(currentScreenType() == SCREEN_SAVEGAME || currentScreenType() == SCREEN_LOADGAME);
    return static_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
}

/**
 * @param slot                          Slot of the save or the load menu.
 * @return                              Name that the menu lists the slot under.
 */
static std::string displayName(const SavegameSlot &slot) {
    return slot.fileName.empty() ? localization->str(LSTR_NEW_SAVE) : slot.header.name;
}

/**
 * @param type                          `SCREEN_SAVEGAME` or `SCREEN_LOADGAME`.
 * @return                              Prefix of the ids of the menu's widgets.
 */
static std::string_view idPrefix(ScreenType type) {
    return type == SCREEN_SAVEGAME ? "SaveMenu" : "LoadMenu";
}

GUIWindow_SaveLoad::GUIWindow_SaveLoad(ScreenType type, bool inGame) :
    GameMenuPage(inGame ? GAME_MENU_OVER_GAME : GAME_MENU_ALONE), _slotList(idPrefix(type)) {
    setScreenType(type);
    bool save = type == SCREEN_SAVEGAME;

    if (inGame) {
        _dialog.setBackground(assets->getIcon("loadsave"));
        _title.setImage(assets->getIcon(save ? "save_up" : "load_up"));
        _saveLoad.setImage(assets->getIcon(save ? "LS_saveU" : "LS_loadU"));
        _cancel.setImage(assets->getIcon("x_u"));
        view()->setFixedSize(_dialog.background()->size());
        view()->addChild(&_dialog, {0, 0});
    } else {
        _dialog.setFixedSize({460, 344}); // The main menu's frame has the art of the dialog in it.
        _mainMenuFrame.setBackground(assets->getIcon("lsave640.pcx"));
        _mainMenuFrame.addChild(&_dialog, {90, 68});
        page()->grid()->centerMiddleCell();
        page()->addChild(&_mainMenuFrame, 1, 1);
    }
    _dialog.addChild(&_title, {10, 131});

    _slotList.activated().connect(this, [this] { _saveLoad.press(); });
    _dialog.addChild(&_slotList, SLOT_LIST_POSITION);
    _slotList.setFocus();

    _saveLoad.setId(fmt::format("{}_{}", idPrefix(type), save ? "Save" : "Load"));
    _saveLoad.setPressedImage(assets->getIcon(save ? "LS_saveD" : "LS_loadD"));
    _dialog.addChild(&_saveLoad, {233, 294});
    _cancel.setId(fmt::format("{}_Cancel", idPrefix(type)));
    _cancel.clicked().connect(this, [this, inGame] {
        if (inGame)
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        escape();
    });
    _cancel.setPressedImage(assets->getIcon("x_d"));
    _dialog.addChild(&_cancel, {inGame ? 343 : 342, 294}); // The main menu's frame has the art a pixel left.

    _dialog.addChild(&_thumbnail, {268, 163});
    for (Label *label : {&_location, &_time}) {
        label->setFont(assets->pFontSmallnum.get());
        label->setWordWrap(true);
        label->setFixedWidth(220);
        label->setAlignment(LABEL_ALIGN_CENTER);
    }
    _dialog.addChild(&_location, {232, 149 - assets->pFontSmallnum->GetHeight()});
    _dialog.addChild(&_time, {232, 253});
}

GUIWindow_SaveLoad::~GUIWindow_SaveLoad() = default;

void GUIWindow_SaveLoad::setSelectedSlotName(std::string_view name) {
    assert(hasSelectedSlot());
    SavegameSlot &slot = _slots[_slotList.currentIndex()];
    slot.header.name = name;
    _slotList.setName(_slotList.currentIndex(), displayName(slot));
}

void GUIWindow_SaveLoad::updateWidgets() {
    bool showSlot = hasSelectedSlot() && !selectedSlot().fileName.empty();
    _thumbnail.setImage(showSlot ? selectedSlot().thumbnail : nullptr);
    if (showSlot) {
        const SavegameSlot &slot = selectedSlot();
        _location.setText(pMapTable->pInfos[pMapTable->GetMapInfo(slot.header.locationName)].name);
        CivilTime time = slot.header.playingTime.toCivilTime();
        _time.setText(fmt::format("{} {}:{:02} {}\n{} {} {}", localization->dayName(time.dayOfWeek - 1), time.hourAmPm,
                                  time.minute, localization->amPm(time.isPm), time.day,
                                  localization->monthName(time.month - 1), time.year));
    } else {
        _location.setText("");
        _time.setText("");
    }
    _slotList.updateRows();
}

bool GUIWindow_SaveLoad::wheelEvent(const PlatformWheelEvent *event) {
    _wheelNotches.turn(event, [this] { _slotList.scrollBar()->triggerAction(SLIDER_SINGLE_STEP_SUB); },
                       [this] { _slotList.scrollBar()->triggerAction(SLIDER_SINGLE_STEP_ADD); });
    return true;
}

void GUIWindow_SaveLoad::setSlots(std::vector<SavegameSlot> slots) {
    _slots = std::move(slots);
    std::vector<std::string> names;
    std::ranges::transform(_slots, std::back_inserter(names), &displayName);
    _slotList.setNames(std::move(names));
    if (auto pos = std::ranges::find(_slots, engine->_lastLoadedSaveFileName, &SavegameSlot::fileName); pos != _slots.end()) {
        _slotList.setCurrentIndex(pos - _slots.begin());
        _slotList.scrollBar()->setValue(pos - _slots.begin());
    }
}

GUIWindow_Save::GUIWindow_Save() : GUIWindow_SaveLoad(SCREEN_SAVEGAME, true) {
    // The currently loaded save is selected, so that just clicking the save button saves over it. There might be none,
    // e.g. when playing a new game. Then it's the new save slot, which is shown first.
    setSlots(saveMenuSlots());

    _nameEdit.setId("SaveMenu_Name");
    _nameEdit.setFont(assets->pFontSmallnum.get());
    _nameEdit.setColor(colorTable.LaserLemon);
    _nameEdit.setMaxLength(19);
    _nameEdit.setTruncated(true);
    _nameEdit.setFixedWidth(175); // The cursor goes after it.
    _dialog.addChild(&_nameEdit, {0, 0});
    _nameEdit.accepted().connect(this, [this] {
        if (acceptName())
            _saveLoad.click();
    });
    _nameEdit.cancelled().connect(this, &GUIWindow_Save::escape);

    _slotList.rowClicked().connect(this, [this] { _isEditingName = false; });
    _slotList.currentIndexChanged().connect(this, [this] { _isEditingName = false; });
    _slotList.slotDoubleClicked().connect(this, [this] { editName(selectedSlot().fileName.empty() ? std::string() : selectedSlot().header.name); });
    _saveLoad.clicked().connect(this, &GUIWindow_Save::save);
    updateWidgets();
}

void GUIWindow_Save::save() {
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

void GUIWindow_Save::updateWidgets() {
    std::optional<Pointi> namePosition = _slotList.currentNamePosition();
    if (namePosition)
        _dialog.moveChild(&_nameEdit, SLOT_LIST_POSITION + *namePosition);
    _nameEdit.setVisible(_isEditingName && namePosition);
    _slotList.setCurrentNameVisible(!_nameEdit.isVisible());
    GUIWindow_SaveLoad::updateWidgets();
}

void GUIWindow_Save::editName(std::string name) {
    _isEditingName = true;
    _slotList.showCurrent();
    _nameEdit.startEdit(std::move(name));
    updateWidgets(); // Puts the field over the slot's name.
}

bool GUIWindow_Save::acceptName() {
    if (_nameEdit.text().empty())
        return false;
    setSelectedSlotName(_nameEdit.text());
    _isEditingName = false;
    return true;
}

GUIWindow_Load::GUIWindow_Load(bool ingame) : GUIWindow_SaveLoad(SCREEN_LOADGAME, ingame) {
    _reading.setFont(assets->pFontSmallnum.get());
    _reading.setText(localization->str(LSTR_READING));
    _dialog.addChild(&_reading, {17, 191});
    _readTimer.timeout().connect(this, &GUIWindow_Load::readSlots);
    _readTimer.startOnce(1_ticks); // In the next frame, reading many saves takes a while.

    _slotList.slotDoubleClicked().connect(this, [this] { _saveLoad.click(); });
    _saveLoad.clicked().connect(this, [this] {
        if (hasSelectedSlot())
            _loadChosen.emit(selectedSlot().fileName);
    });
    updateWidgets();
}

void GUIWindow_Load::readSlots() {
    _readTimer.stop();
    _reading.setVisible(false);
    setSlots(loadMenuSlots());
}

void GUIWindow_Load::escape() {
    _closeRequested.emit();
}

void GUIWindow_Load::quickLoad() {
    if (_readTimer.isActive())
        readSlots();
    auto pos = std::ranges::find(slots(), getCurrentQuickSave(), &SavegameSlot::fileName);
    if (pos == slots().end()) { // A save that can't be read isn't listed either.
        MM_ERROR("No quick save could be found!");
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    _slotList.setCurrentIndex(pos - slots().begin());
    _saveLoad.click();
}
