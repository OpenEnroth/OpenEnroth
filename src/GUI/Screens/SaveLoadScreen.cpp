#include "SaveLoadScreen.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Resources/LOD.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/Widgets/PressSound.h"

#include "Media/Audio/AudioPlayer.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIFont.h"

#include "Library/Image/Pcx.h"
#include "Library/Logger/Logger.h"
#include "Library/Snapshots/SnapshotSerialization.h"

#include "Utility/Exception.h"
#include "Utility/String/Ascii.h"

#include "MenuScreen.h"
#include "OpenScreens.h"

std::vector<SavegameSlot> loadMenuSlots() {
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
            if (!pGames_LOD->exists(save.header.locationName))
                throw Exception("Map '{}' doesn't exist", save.header.locationName);
        } catch (const std::exception &e) {
            MM_ERROR("Savegame '{}' is corrupted: {}", entry.name, e.what());
            slot.isCorrupted = true;
        }
        slot.header = save.header;

        // Show autosave & quicksave titles in the current language - the stored titles are in whatever language
        // was active when the save was made.
        if (ascii::noCaseEquals(slot.fileName, autosaveFileName)) {
            slot.header.name = localization->str(LSTR_AUTOSAVE);
        } else if (ascii::noCaseStartsWith(slot.fileName, quickSaveFileNamePrefix)) {
            slot.header.name = localization->str(LSTR_QUICKSAVE);
        }

        if (slot.header.name.empty()) // Unreadable saves and foreign ones with blank titles - fall back to the file name.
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

SaveLoadScreen *saveLoadMenu() {
    return dynamic_cast<SaveLoadScreen *>(activeScreen());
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

static constexpr Pointi SLOT_LIST_POSITION = {12, 189}; // In the dialog.
static constexpr Pointi MAIN_MENU_DIALOG_POSITION = {90, 68}; // In the frame that the main menu's load menu has.

SaveLoadScreen::SaveLoadScreen(ScreenType type, MenuPlace place) :
    MenuScreen(place),
    _slotList(idPrefix(type), assets->getIcon(place == MENU_OVER_GAME ? "loadsave" : "lsave640.pcx"),
              place == MENU_OVER_GAME ? SLOT_LIST_POSITION : MAIN_MENU_DIALOG_POSITION + SLOT_LIST_POSITION) {
    setScreenType(type);
    bool save = type == SCREEN_SAVEGAME;

    if (place == MENU_OVER_GAME) {
        _dialog.setBackground(assets->getIcon("loadsave"));
        _title.setImage(assets->getIcon(save ? "save_up" : "load_up"));
        _saveLoad.setImage(assets->getIcon(save ? "LS_saveU" : "LS_loadU"));
        _cancel.setImage(assets->getIcon("x_u"));
        view()->setFixedSize(_dialog.background()->size());
        view()->addChild(&_dialog, {0, 0});
    } else {
        _dialog.setFixedSize({460, 344}); // The main menu's frame has the art of the dialog in it.
        _mainMenuFrame.setBackground(assets->getIcon("lsave640.pcx"));
        _mainMenuFrame.addChild(&_dialog, MAIN_MENU_DIALOG_POSITION);
        page()->grid()->centerMiddleCell();
        page()->addChild(&_mainMenuFrame, 1, 1);
    }
    _dialog.addChild(&_title, {10, 131});

    _slotList.activated().connect(this, [this] { _saveLoad.click(); });
    _dialog.addChild(&_slotList, SLOT_LIST_POSITION);
    _slotList.setFocus();

    _saveLoad.setId(fmt::format("{}_{}", idPrefix(type), save ? "Save" : "Load"));
    _saveLoad.setPressedImage(assets->getIcon(save ? "LS_saveD" : "LS_loadD"));
    _dialog.addChild(&_saveLoad, {233, 294});
    _cancel.setId(fmt::format("{}_Cancel", idPrefix(type)));
    _cancel.clicked().connect(this, &SaveLoadScreen::escape);
    _cancel.setPressedImage(assets->getIcon("x_d"));
    for (Button *button : {&_saveLoad, &_cancel})
        addPressSound(button);
    _dialog.addChild(&_cancel, {place == MENU_OVER_GAME ? 343 : 342, 294}); // The main menu's frame has the art a pixel left.

    _dialog.addChild(&_thumbnail, {268, 163});
    for (Label *label : {&_location, &_time, &_corrupted}) {
        label->setFont(assets->pFontSmallnum.get());
        label->setWordWrap(true);
        label->setFixedWidth(220);
        label->setAlignment(LABEL_ALIGN_CENTER);
    }
    _dialog.addChild(&_location, {232, 149 - assets->pFontSmallnum->GetHeight()});
    _dialog.addChild(&_time, {232, 253});
    _corrupted.setFixedWidth(150); // As wide as the picture.
    _corrupted.setText(localization->str(LSTR_SAVE_IS_CORRUPTED));
    _dialog.addChild(&_corrupted, {268, 203});
}

SaveLoadScreen::~SaveLoadScreen() = default;

void SaveLoadScreen::updateWidgets() {
    bool isCorrupted = hasSelectedSlot() && selectedSlot().isCorrupted;
    bool showSlot = hasSelectedSlot() && !selectedSlot().fileName.empty() && !isCorrupted;
    _corrupted.setVisible(isCorrupted);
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
}

bool SaveLoadScreen::wheelEvent(const PlatformWheelEvent *event) {
    return _slotList.scrollBar()->event(event);
}

void SaveLoadScreen::setSlots(std::vector<SavegameSlot> slots) {
    _slots = std::move(slots);
    std::vector<std::string> names;
    std::ranges::transform(_slots, std::back_inserter(names), &displayName);
    _slotList.setTexts(std::move(names));
    selectSlot(engine->_lastLoadedSaveFileName);
}

bool SaveLoadScreen::selectSlot(std::string_view fileName) {
    auto pos = std::ranges::find(_slots, fileName, &SavegameSlot::fileName);
    if (pos == _slots.end())
        return false;
    _slotList.setCurrentIndex(pos - _slots.begin());
    _slotList.showAtTop(pos - _slots.begin());
    return true;
}

bool SaveLoadScreen::checkSelectedSlot() {
    if (!hasSelectedSlot())
        return false;

    SavegameSlot &slot = _slots[_slotList.currentIndex()];
    if (canLoadGame(slot.fileName))
        return true;

    pAudioPlayer->playUISound(SOUND_error);
    slot.isCorrupted = true;
    return false;
}
