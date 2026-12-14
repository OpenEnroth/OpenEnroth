#include "GUI/UI/UISaveLoad.h"

#include <algorithm>
#include <cmath>
#include <memory>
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

#include "Io/KeyboardInputHandler.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UiPresentation.h"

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

GUIWindow_SaveLoad *saveLoadMenu() {
    assert(current_screen_type == SCREEN_SAVEGAME || current_screen_type == SCREEN_LOADGAME);
    return static_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
}

GUIWindow_SaveLoad::GUIWindow_SaveLoad(WindowType type, bool inGame) : GameScreenOverlay(type, CHARACTERS_INACTIVE), _inGame(inGame) {
    bool save = type == WINDOW_SAVE;
    std::string_view prefix = save ? "SaveMenu" : "LoadMenu";

    // The main menu's frame has the art of the dialog in it.
    if (inGame) {
        _dialog.setBackground(assets->getIcon("loadsave"));
        _title.setImage(assets->getIcon(save ? "save_up" : "load_up"));
        _saveLoadArt.setImage(assets->getIcon(save ? "LS_saveU" : "LS_loadU"));
        _cancelArt.setImage(assets->getIcon("x_u"));
        view().setSize(_dialog.background()->size());
        view().addChild(&_dialog, {0, 0});
    } else {
        _dialog.setSize({460, 344});
        _mainMenuGui = std::make_unique<Gui>();
        _mainMenuFrame.setBackground(assets->getIcon("lsave640.pcx"));
        _mainMenuFrame.addChild(&_dialog, {90, 68});
        _mainMenuGui->root().addChild(&_mainMenuFrame.layoutBox(), 1, 1);
        _mainMenuGui->root().setRow(0, {.stretch = 1});
        _mainMenuGui->root().setRow(2, {.stretch = 1});
        _mainMenuGui->root().setColumn(0, {.stretch = 1});
        _mainMenuGui->root().setColumn(2, {.stretch = 1});
        _mainMenuGui->addWidget(&_mainMenuFrame);
    }
    _dialog.addChild(&_title, {10, 131});
    _dialog.addChild(&_saveLoadArt, {233, 294});
    _dialog.addChild(&_cancelArt, {343, 294});

    for (int i = 0; i < 7; i++) {
        Button &button = _slotButtons[i];
        button.setId(fmt::format("{}_Slot{}", prefix, i));
        button.setMessage(UIMSG_SelectLoadSlot, i);
        button.setSize({191, 18});
        _dialog.addChild(&button, {13, 190 + 21 * i});

        Label &name = _slotNames[i];
        name.setFont(assets->pFontSmallnum.get());
        name.setFixedWidth(185);
        name.setTruncated(true);
        _dialog.addChild(&name, {19, 191 + 21 * i});
    }

    _saveLoad.setId(fmt::format("{}_{}", prefix, save ? "Save" : "Load"));
    _saveLoad.setMessage(UIMSG_SaveLoadBtn);
    _saveLoad.setSize({105, 40});
    _saveLoad.setPressedImage(assets->getIcon(save ? "LS_saveD" : "LS_loadD"));
    _dialog.addChild(&_saveLoad, {233, 294});
    _cancel.setId(fmt::format("{}_Cancel", prefix));
    _cancel.setMessage(UIMSG_Cancel);
    _cancel.setSize({105, 40});
    _cancel.setPressedImage(assets->getIcon("x_d"));
    _dialog.addChild(&_cancel, {342, 294});
    _up.setMessage(UIMSG_ArrowUp);
    _up.setSize({17, 17});
    _up.setPressedImage(assets->getIcon("ar_up_dn"));
    _dialog.addChild(&_up, {207, 191});
    _down.setMessage(UIMSG_DownArrow);
    _down.setSize({17, 17});
    _down.setPressedImage(assets->getIcon("ar_dn_dn"));
    _dialog.addChild(&_down, {207, 315});
    _scrollBar.setId(fmt::format("{}_Scroll", prefix));
    _scrollBar.setMessage(UIMSG_SaveLoadScroll);
    _scrollBar.setSize({17, 107});
    _scrollBar.setOrientation(SLIDER_VERTICAL);
    _scrollBar.setKnob(assets->getIcon("con_x"), {1, 1});
    _dialog.addChild(&_scrollBar, {207, 208});

    for (Button &button : _slotButtons)
        addWidgetButton(&button);
    for (Button *button : std::initializer_list<Button *>{&_saveLoad, &_cancel, &_up, &_down, &_scrollBar})
        addWidgetButton(button);

    _dialog.addChild(&_thumbnail, {268, 163});
    for (Label *label : {&_location, &_time}) {
        label->setFont(assets->pFontSmallnum.get());
        label->setWordWrap(true);
        label->setFixedWidth(220);
        label->setAlignment(LABEL_ALIGN_CENTER);
    }
    _dialog.addChild(&_location, {232, 149 - assets->pFontSmallnum->GetHeight()});
    _dialog.addChild(&_time, {232, 253});
    _reading.setFont(assets->pFontSmallnum.get());
    _dialog.addChild(&_reading, {17, 191});
}

GUIWindow_SaveLoad::~GUIWindow_SaveLoad() {
    keyboardInputHandler->EndTextInput(this); // Save slots are renamed in place.
}

Gui *GUIWindow_SaveLoad::gui() {
    return _mainMenuGui ? _mainMenuGui.get() : GameScreenOverlay::gui();
}

void GUIWindow_SaveLoad::preselectSlot(std::string_view fileName) {
    auto pos = std::ranges::find(_slots, fileName, &SavegameSlot::fileName);
    if (pos == _slots.end())
        return;
    _selectedSlot = pos - _slots.begin();
    _scrollPosition = std::min(_selectedSlot, std::max<int>(0, std::ssize(_slots) - 7));
}

void GUIWindow_SaveLoad::showReading() {
    _reading.setText(localization->str(LSTR_READING));
    updateUiPresentation();
    if (_mainMenuGui)
        _mainMenuGui->paint();
    else
        GameScreenOverlay::Update();
    render->Present();
    _reading.setText("");
}

void GUIWindow_SaveLoad::saveLoadButtonPressed() {
    _pendingMessage = current_screen_type == SCREEN_SAVEGAME ? UIMSG_SaveGame : UIMSG_LoadGame;
}

void GUIWindow_SaveLoad::cancelButtonPressed() {
    _pendingMessage = UIMSG_Escape;
}

void GUIWindow_SaveLoad::upArrowPressed() {
    _scrollPosition = std::max(0, _scrollPosition - 1);
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

void GUIWindow_SaveLoad::downArrowPressed() {
    if (_scrollPosition + 7 < std::ssize(_slots))
        ++_scrollPosition;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

void GUIWindow_SaveLoad::scrollTo(int offset) {
    int slotCount = std::ssize(_slots);
    if (slotCount < 7)
        return; // Too few saves to scroll yet.
    float fmy = static_cast<float>(offset) / 107.0f; // The height of the scroll bar.
    int newPosition = std::round((slotCount - 7) * fmy);
    _scrollPosition = std::clamp(newPosition, 0, slotCount - 7);
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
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

    int slotCount = std::ssize(_slots);
    int stopPos = 0;
    if (slotCount > 7) {
        stopPos = (float(_scrollPosition) / (slotCount - 7)) * 89.0f;
        if (_scrollPosition > slotCount - 7)
            stopPos = 89;
    }
    _scrollBar.setStep(stopPos);

    for (int row = 0; row < 7; row++) {
        Label &name = _slotNames[row];
        int i = _scrollPosition + row;
        if (i >= slotCount || !_reading.text().empty()) {
            name.setText("");
            continue;
        }

        bool editing = keyboard_input_status == WINDOW_INPUT_IN_PROGRESS && i == _selectedSlot;
        bool cursor = platform->tickCount() % 1000 > 500;
        name.setColor(i == _selectedSlot ? colorTable.LaserLemon : colorTable.White);
        if (editing) {
            name.setFixedWidth(175);
            name.setText(keyboardInputHandler->GetTextInput() + (cursor ? "_" : ""));
        } else {
            name.setFixedWidth(185);
            name.setText(_slots[i].fileName.empty() ? localization->str(LSTR_NEW_SAVE) : _slots[i].header.name);
        }
    }
}

void GUIWindow_SaveLoad::Update() {
    if (keyboard_input_status == WINDOW_INPUT_CONFIRMED) {
        keyboard_input_status = WINDOW_INPUT_NONE;
        if (keyboardInputHandler->GetTextInput().empty()) {
            // Saves need a name, keep the input open.
            keyboardInputHandler->StartTextInput(TEXT_INPUT_TEXT, 19, this);
        } else {
            setSelectedSlotName(keyboardInputHandler->GetTextInput());
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_SaveGame, 0, 0);
        }
    }

    updateWidgets();
    if (_mainMenuGui) {
        _mainMenuGui->paint();
    } else {
        GameScreenOverlay::Update();
    }

    if (_pendingMessage != UIMSG_0)
        engine->_messageQueue->addMessageCurrentFrame(std::exchange(_pendingMessage, UIMSG_0), 0, 0);
}

GUIWindow_Save::GUIWindow_Save() : GUIWindow_SaveLoad(WINDOW_SAVE, true) {
    _slots = saveMenuSlots(); // New save slot is shown first.

    // Pre-select the currently loaded save, so that just clicking the save button saves over it. There might be
    // none, e.g. when playing a new game - then the new save slot stays selected.
    preselectSlot(engine->_lastLoadedSaveFileName);
}

void GUIWindow_Save::slotClicked(int slotIndex, bool isDoubleClick) {
    if (keyboard_input_status == WINDOW_INPUT_IN_PROGRESS)
        keyboardInputHandler->EndTextInput();
    int slot = _scrollPosition + slotIndex;
    if (slot >= std::ssize(_slots))
        return; // Clicked below the last slot.
    _selectedSlot = slot;
    if (isDoubleClick) {
        keyboardInputHandler->StartTextInput(TEXT_INPUT_TEXT, 19, this);
        if (!selectedSlot().fileName.empty())
            keyboardInputHandler->SetTextInput(selectedSlot().header.name);
    }
}

GUIWindow_Load::GUIWindow_Load(bool ingame) : GUIWindow_SaveLoad(WINDOW_LOAD, ingame) {
    current_screen_type = SCREEN_LOADGAME;

    showReading();

    _slots = loadMenuSlots();

    // Pre-select the last loaded save.
    preselectSlot(engine->_lastLoadedSaveFileName);
}

void GUIWindow_Load::slotClicked(int slotIndex, bool isDoubleClick) {
    if (keyboard_input_status == WINDOW_INPUT_IN_PROGRESS)
        keyboardInputHandler->EndTextInput();
    int slot = _scrollPosition + slotIndex;
    if (slot >= std::ssize(_slots))
        return; // Clicked below the last save.
    _selectedSlot = slot;
    if (isDoubleClick)
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_LoadGame, 0, 0);
}

void GUIWindow_Load::quickLoad() {
    auto pos = std::ranges::find(_slots, getCurrentQuickSave(), &SavegameSlot::fileName);
    if (pos != _slots.end()) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        _selectedSlot = pos - _slots.begin();
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_LoadGame, 0, 0);
    } else {
        MM_ERROR("QuickLoadGame:: No quick save could be found!");
        pAudioPlayer->playUISound(SOUND_error);
    }
}
