#include "SaveLoadScreen.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Tables/MapTable.h"

#include "Media/Audio/AudioPlayer.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"

#include "Library/Image/Pcx.h"
#include "Library/Logger/Logger.h"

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

        std::optional<SaveGameLite> save = readSaveGameLite(entry.name);
        if (!save)
            continue;

        SavegameSlot slot;
        slot.fileName = entry.name;
        slot.header = save->header;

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
            slot.thumbnail = GraphicsImage::Create(pcx::decode(save->thumbnail)); // TODO(captainurist): lazy-load.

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
    assert(currentScreenType() == SCREEN_SAVEGAME || currentScreenType() == SCREEN_LOADGAME);
    return static_cast<SaveLoadScreen *>(pGUIWindow_CurrentMenu.get());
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

SaveLoadScreen::SaveLoadScreen(ScreenType type, bool inGame) :
    MenuScreen(inGame ? MENU_OVER_GAME : MENU_ALONE), _slotList(idPrefix(type)) {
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

SaveLoadScreen::~SaveLoadScreen() = default;

void SaveLoadScreen::setSelectedSlotName(std::string_view name) {
    assert(hasSelectedSlot());
    SavegameSlot &slot = _slots[_slotList.currentIndex()];
    slot.header.name = name;
    _slotList.setName(_slotList.currentIndex(), displayName(slot));
}

void SaveLoadScreen::updateWidgets() {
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

bool SaveLoadScreen::wheelEvent(const PlatformWheelEvent *event) {
    _wheelNotches.turn(event, [this] { _slotList.scrollBar()->triggerAction(SLIDER_SINGLE_STEP_SUB); },
                       [this] { _slotList.scrollBar()->triggerAction(SLIDER_SINGLE_STEP_ADD); });
    return true;
}

void SaveLoadScreen::setSlots(std::vector<SavegameSlot> slots) {
    _slots = std::move(slots);
    std::vector<std::string> names;
    std::ranges::transform(_slots, std::back_inserter(names), &displayName);
    _slotList.setNames(std::move(names));
    if (auto pos = std::ranges::find(_slots, engine->_lastLoadedSaveFileName, &SavegameSlot::fileName); pos != _slots.end()) {
        _slotList.setCurrentIndex(pos - _slots.begin());
        _slotList.scrollBar()->setValue(pos - _slots.begin());
    }
}
