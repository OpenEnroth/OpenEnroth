#include "KeyBindingsScreen.h"

#include <array>
#include <cassert>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Localization.h"

#include "GUI/GUIEnums.h"
#include "GUI/Widgets/StatusBar.h"

#include "Io/InputEnumFunctions.h"
#include "Io/KeyboardActionMapping.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"

#include "Core/Serialization/PlatformKeySerialization.h"

#include "GameMenuScreen.h"
#include "OptionsScreen.h"

static constexpr Color ui_gamemenu_keys_action_name_color = colorTable.White;
static constexpr Color ui_gamemenu_keys_key_selection_blink_color_1 = colorTable.Temptress;
static constexpr Color ui_gamemenu_keys_key_selection_blink_color_2 = colorTable.Sunflower;
static constexpr Color ui_gamemenu_keys_key_default_color = colorTable.White;

//----- (00414D24) --------------------------------------------------------
Color KeyBindingsScreen::keyColor(InputAction action) const {
    if (_waitingAction == action) {
        // TODO(pskelton): #time check tickcount usage here
        if (platform->tickCount() % 1000 < 500) {
            return ui_gamemenu_keys_key_selection_blink_color_1;
        } else {
            return ui_gamemenu_keys_key_selection_blink_color_2;
        }
    } else if (_conflicts.contains(action)) {
        int intensity;

        int time = platform->tickCount() % 800;
        if (time < 400) {
            intensity = -70 + 70 * time / 400;
        } else {
            intensity = +70 - 70 * time / 800;
        }

        return Color(185 + intensity, 40 + intensity / 4, 40 + intensity / 4);
    }

    return ui_gamemenu_keys_key_default_color;
}

KeyBindingsScreen::KeyBindingsScreen() {
    setScreenType(SCREEN_KEYBOARD_OPTIONS);
    view()->setBackground(assets->getIcon("optkb"));

    _return.setId("KeyBinding_Return");
    _return.clicked().connect(this, &KeyBindingsScreen::escape);
    _return.setFixedSize({214, 40});
    view()->addChild(&_return, {233, 294});
    _page2.setFixedSize({108, 20});
    view()->addChild(&_page2, {119, 294});
    _page1.setFixedSize({108, 20});
    view()->addChild(&_page1, {11, 294});
    _options.setId("KeyBinding_Options");
    _options.setFixedSize({108, 20});
    view()->addChild(&_options, {11, 316});
    _default.setId("KeyBinding_Default");
    _default.setFixedSize({108, 20});
    view()->addChild(&_default, {119, 316});
    _page1.setCheckedImage(assets->getIcon("optkb_1"));
    _page2.setCheckedImage(assets->getIcon("optkb_2"));
    _page1.clicked().connect(this, [this] { showPage(0); });
    _page2.clicked().connect(this, [this] { showPage(1); });
    _options.clicked().connect(this, [] { showMenuPage(std::make_unique<OptionsScreen>()); });
    _default.clicked().connect(this, [this] {
        _keyMap = keyboardActionMapping->defaultKeybindings(KEYBINDINGS_CONFIGURABLE);
        keyboardActionMapping->applyKeybindings(_keyMap);
        _conflicts.clear();
        pAudioPlayer->playUISound(SOUND_chimes);
    });

    // The art has a cell for each action's name and one for its key, and a gap between the two halves of the table.
    for (auto [column, width] : {std::pair(0, 104), std::pair(1, 110), std::pair(2, 9), std::pair(3, 104), std::pair(4, 110)})
        _table.grid()->setColumn(column, {.minSize = width});
    for (int row = 0; row < ROWS; row++)
        _table.grid()->setRow(row, {.minSize = 19});
    _table.grid()->setRowSpacing(2);
    view()->addChild(&_table, {11, 134});

    for (int i = 0; i < 2 * ROWS; i++) {
        int row = i % ROWS;
        int column = 3 * (i / ROWS);
        _keys[i].setId(fmt::format("KeyBinding_Key{}", i));
        _table.addChild(&_keys[i], row, column + 1);
        _keys[i].clicked().connect(this, [this, i] { changeKey(i); });
        _keys[i].keyChosen().connect(this, [this, i] { bindKey(_keys[i].key()); });

        for (Label *label : {&_actionNames[i], &_keyNames[i]}) {
            label->setFont(assets->pFontLucida.get());
            label->layout()->setMargins({4, 0, 0, 0});
        }
        _table.addChild(&_actionNames[i], row, column);
        _table.addChild(&_keyNames[i], row, column + 1);
    }

    showPage(0);

    _conflicts.clear();
    _keyMap = keyboardActionMapping->currentKeybindings(KEYBINDINGS_CONFIGURABLE);
    updateWidgets();
}

bool KeyBindingsScreen::wheelEvent(const PlatformWheelEvent *event) {
    _wheelNotches.turn(event, [this] { showPage(0); }, [this] { showPage(1); });
    return true;
}

KeyBindingsScreen::~KeyBindingsScreen() = default;

void KeyBindingsScreen::showPage(int page) {
    _page = page;
    _page1.setChecked(page == 0);
    _page2.setChecked(page == 1);
}

void KeyBindingsScreen::changeKey(int index) {
    if (_waitingAction != INPUT_ACTION_INVALID) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    _waitingAction = static_cast<InputAction>(_page * 2 * ROWS + index);
    _keys[index].waitForKey();
}

//----- (004142D3) --------------------------------------------------------
void KeyBindingsScreen::updateWidgets() {
    int firstAction = _page * 2 * ROWS;
    for (int i = 0; i < 2 * ROWS; i++) {
        InputAction action = static_cast<InputAction>(firstAction + i);
        _actionNames[i].setText(GetDisplayName(action));
        _actionNames[i].setColor(ui_gamemenu_keys_action_name_color);
        _keyNames[i].setText(GetDisplayName(_keyMap[action]));
        _keyNames[i].setColor(keyColor(action));
    }
}

void KeyBindingsScreen::escape() {
    bool hasConflicts = !_conflicts.empty();

    if (hasConflicts) {
        pAudioPlayer->playUISound(SOUND_error);
        return; // deny to exit options until all key conflicts are solved
    } else {
        keyboardActionMapping->applyKeybindings(_keyMap);
    }

    showGameMenu();
}

void KeyBindingsScreen::bindKey(PlatformKey key) {
    _keyMap[_waitingAction] = key;
    _waitingAction = INPUT_ACTION_INVALID;

    _conflicts.clear();
    for (auto x : _keyMap) {
        for (auto y : _keyMap) {
            if (x.first != y.first && x.second == y.second) {
                _conflicts.insert(x.first);
                _conflicts.insert(y.first);
            }
        }
    }

    engine->_statusBar->clearAll();
    if (!_conflicts.empty())
        engine->_statusBar->setEvent(LSTR_KEY_CONFLICT);
}
