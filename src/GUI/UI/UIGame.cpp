#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include <memory>
#include <optional>

#include "GUI/UI/UIGame.h"

#include "ItemGrid.h"
#include "Application/Game.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Timer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/Books/LloydsBook.h"
#include "GUI/UI/Books/TownPortalBook.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UISpellbook.h"

#include "Io/InputEnumFunctions.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Core/Serialization/PlatformKeySerialization.h"

#include "Library/Signals/DeferredCalls.h"

std::array<int, 8> BtnTurnCoord = {
    {0xA4, 0x5D, 0x16, 0xB, 0x5, 0xD, 0x7, 0x3B}};

std::shared_ptr<GraphicsImage> game_ui_statusbar;
std::shared_ptr<GraphicsImage> game_ui_rightframe;
std::shared_ptr<GraphicsImage> game_ui_topframe;
std::shared_ptr<GraphicsImage> game_ui_leftframe;
std::shared_ptr<GraphicsImage> game_ui_bottomframe;

std::shared_ptr<GraphicsImage> game_ui_monster_hp_green;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_yellow;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_red;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_background;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_border_left;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_border_right;

std::shared_ptr<GraphicsImage> game_ui_minimap_frame;              // 5079D8
std::shared_ptr<GraphicsImage> game_ui_minimap_compass;            // 5079B4
std::array<std::shared_ptr<GraphicsImage>, 8> game_ui_minimap_dirs;

std::shared_ptr<GraphicsImage> game_ui_menu_quit;
std::shared_ptr<GraphicsImage> game_ui_menu_resume;
std::shared_ptr<GraphicsImage> game_ui_menu_controls;
std::shared_ptr<GraphicsImage> game_ui_menu_save;
std::shared_ptr<GraphicsImage> game_ui_menu_load;
std::shared_ptr<GraphicsImage> game_ui_menu_new;
std::shared_ptr<GraphicsImage> game_ui_menu_options;

std::shared_ptr<GraphicsImage> game_ui_tome_storyline;
std::shared_ptr<GraphicsImage> game_ui_tome_calendar;
std::shared_ptr<GraphicsImage> game_ui_tome_maps;
std::shared_ptr<GraphicsImage> game_ui_tome_autonotes;
std::shared_ptr<GraphicsImage> game_ui_tome_quests;

std::shared_ptr<GraphicsImage> game_ui_btn_rest;
std::shared_ptr<GraphicsImage> game_ui_btn_cast;
std::shared_ptr<GraphicsImage> game_ui_btn_zoomin;
std::shared_ptr<GraphicsImage> game_ui_btn_zoomout;
std::shared_ptr<GraphicsImage> game_ui_btn_quickref;
std::shared_ptr<GraphicsImage> game_ui_btn_settings;

std::shared_ptr<GraphicsImage> game_ui_menu_options_video_background;
std::shared_ptr<GraphicsImage> game_ui_menu_options_video_bloodsplats;
std::shared_ptr<GraphicsImage> game_ui_menu_options_video_coloredlights;
std::shared_ptr<GraphicsImage> game_ui_menu_options_video_tinting;
std::array<std::shared_ptr<GraphicsImage>, 10> game_ui_menu_options_video_gamma_positions;
std::array<std::shared_ptr<GraphicsImage>, 5> game_ui_options_controls;

std::shared_ptr<GraphicsImage> game_ui_evtnpc;  // 50795C

std::array<std::array<std::shared_ptr<GraphicsImage>, 56>, 4> game_ui_player_faces;
std::shared_ptr<GraphicsImage> game_ui_player_face_eradicated;
std::shared_ptr<GraphicsImage> game_ui_player_face_dead;

std::shared_ptr<GraphicsImage> game_ui_player_selection_frame;            // 50C98C
std::shared_ptr<GraphicsImage> game_ui_player_alert_yellow;               // 5079C8
std::shared_ptr<GraphicsImage> game_ui_player_alert_red;                  // 5079CC
std::shared_ptr<GraphicsImage> game_ui_player_alert_green;                // 5079D0

std::shared_ptr<GraphicsImage> game_ui_bar_red;
std::shared_ptr<GraphicsImage> game_ui_bar_yellow;
std::shared_ptr<GraphicsImage> game_ui_bar_green;
std::shared_ptr<GraphicsImage> game_ui_bar_blue;

std::shared_ptr<GraphicsImage> game_ui_playerbuff_pain_reflection;
std::shared_ptr<GraphicsImage> game_ui_playerbuff_hammerhands;
std::shared_ptr<GraphicsImage> game_ui_playerbuff_preservation;
std::shared_ptr<GraphicsImage> game_ui_playerbuff_bless;

int game_ui_wizardEye = -1;
int game_ui_torchLight = -1;

bool bFlashHistoryBook;
bool bFlashAutonotesBook;
bool bFlashQuestBook;

extern InputAction currently_selected_action_for_binding;  // 506E68
extern std::unordered_set<InputAction> key_map_conflicted;  // 506E6C
extern std::unordered_map<InputAction, PlatformKey> curr_key_map;

/**
 * @param button                        Button to set up.
 * @param id                            Id for tests, or empty.
 * @param action                        Hotkey action.
 * @param hint                          Status bar text.
 */
static void setUpMenuButton(Button *button, std::string_view id, InputAction action, std::string_view hint) {
    button->setId(std::string(id));
    button->setAction(action);
    button->setHint(std::string(hint));
}

void returnToGameMenu() {
    current_screen_type = SCREEN_MENU;
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_GameMenu>();
}

static void openSaveMenu() {
    if (engine->_currentLoadedMapId == MAP_ARENA) {
        engine->_statusBar->setEvent(LSTR_NO_SAVING_IN_THE_ARENA);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    engine->_statusBar->clearEvent();
    current_screen_type = SCREEN_SAVEGAME;
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Save>();
}

static void openLoadMenu() {
    deferredCalls().clearInput();
    engine->_statusBar->clearEvent();
    current_screen_type = SCREEN_LOADGAME;
    auto menu = std::make_unique<GUIWindow_Load>(true);
    menu->loadChosen().connect(menu.get(), [](const std::string &fileName) {
        loadGame(fileName);
        uGameState = GAME_STATE_LOADING_GAME;
    });
    menu->closeRequested().connect(menu.get(), [] { returnToGameMenu(); });
    pGUIWindow_CurrentMenu = std::move(menu);
}

/**
 * Keeps a button checked while a config option is on, and makes its clicks toggle the option.
 *
 * @param window                        Window of the button, the receiver of the connections.
 * @param button                        Button to bind.
 * @param option                        Option to bind it to.
 */
static void bindToggle(GUIWindow *window, Button *button, ConfigEntry<bool> &option) {
    button->setChecked(option.value());
    option.changed().connect(window, [button, &option] { button->setChecked(option.value()); });
    button->clicked().connect(window, [&option] { option.toggle(); });
}

/**
 * Keeps a slider at the value of a config option, and the option at the value the player sets.
 *
 * @param window                        Window of the slider, the receiver of the connections.
 * @param slider                        Slider to bind.
 * @param option                        Option to bind it to.
 */
static void bindSlider(GUIWindow *window, Slider *slider, ConfigEntry<int> &option) {
    slider->setValue(option.value());
    option.changed().connect(window, [slider, &option] { slider->setValue(option.value()); });
    slider->valueEdited().connect(window, [&option](int value) { option.setValue(value); });
}

/**
 * Replaces the Esc menu's current page.
 *
 * @tparam Page                         Window of the page.
 * @param screen                        Screen type of the page.
 */
template<class Page>
static void openMenuPage(ScreenType screen) {
    deferredCalls().clearInput();
    pGUIWindow_CurrentMenu = std::make_unique<Page>();
    current_screen_type = screen;
}

GUIWindow_GameMenu::GUIWindow_GameMenu() : GameScreenOverlay(WINDOW_GAME_MENU, CHARACTERS_INACTIVE) {
    setModal(true);
    setViewFrameStyle(VIEW_FRAME_STONE);
    game_ui_menu_options = assets->getIcon("options");
    view().setBackground(game_ui_menu_options);

    struct Spec {
        Button *button;
        std::string_view id;
        Pointi position;
        InputAction action;
        LstrId hint;
    };
    // In the order the arrow keys go through them.
    for (const Spec &spec : {Spec{&_newGame, "GameMenu_NewGame", {11, 147}, INPUT_ACTION_NEW_GAME, LSTR_NEW_GAME},
                             Spec{&_saveGame, "GameMenu_SaveGame", {11, 201}, INPUT_ACTION_SAVE_GAME, LSTR_SAVE_GAME},
                             Spec{&_loadGame, "GameMenu_LoadGame", {11, 255}, INPUT_ACTION_LOAD_GAME, LSTR_LOAD_GAME},
                             Spec{&_controls, "GameMenu_Controls", {233, 147}, INPUT_ACTION_OPEN_OPTIONS,
                                  LSTR_SOUND_KEYBOARD_GAME_OPTIONS},
                             Spec{&_quit, "GameMenu_Quit", {233, 201}, INPUT_ACTION_EXIT_GAME, LSTR_QUIT},
                             Spec{&_resume, "GameMenu_Resume", {233, 255}, INPUT_ACTION_BACK_TO_GAME, LSTR_RETURN_TO_GAME}}) {
        setUpMenuButton(spec.button, spec.id, spec.action, localization->str(spec.hint));
        spec.button->setSize({214, 40});
        view().addChild(spec.button, spec.position);
        addWidgetButton(spec.button);
    }
    _newGame.clicked().connect(this, [this] { startNewGame(); });
    _saveGame.clicked().connect(this, [] { openSaveMenu(); });
    _loadGame.clicked().connect(this, [] { openLoadMenu(); });
    _controls.clicked().connect(this, [] { openMenuPage<GUIWindow_GameOptions>(SCREEN_OPTIONS); });
    _quit.clicked().connect(this, [this] { quit(); });
    _resume.clicked().connect(this, [] {
        gameTimer->setPaused(false);
        current_screen_type = SCREEN_GAME;
    });

    setKeyboardControlGroup(6, false, 0, 0);
}

GUIWindow_GameMenu::~GUIWindow_GameMenu() = default;

bool GUIWindow_GameMenu::escape() {
    gameTimer->setPaused(false);
    current_screen_type = SCREEN_GAME;
    return true;
}

void GUIWindow_GameMenu::startNewGame() {
    if (_confirmation != CONFIRM_NEW_GAME) {
        engine->_statusBar->setEvent(LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_START_A_NEW);
        pAudioPlayer->playUISound(SOUND_quest);
        _confirmation = CONFIRM_NEW_GAME;
        return;
    }
    deferredCalls().clearInput();
    uGameState = GAME_STATE_NEWGAME_OUT_GAMEMENU;
    current_screen_type = SCREEN_GAME;
    engine->_statusBar->clearAll();
}

void GUIWindow_GameMenu::quit() {
    if (_confirmation != CONFIRM_QUIT) {
        engine->_statusBar->setEvent(LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_QUIT);
        pAudioPlayer->playUISound(SOUND_quest);
        _confirmation = CONFIRM_QUIT;
        return;
    }
    deferredCalls().clearInput();
    current_screen_type = SCREEN_GAME;
    pAudioPlayer->stopSounds();
    pAudioPlayer->playUISound(SOUND_WoodDoorClosing);
    uGameState = GAME_STATE_GAME_QUITTING_TO_MAIN_MENU;
    engine->_statusBar->clearAll();
}

//----- (00491CB5) --------------------------------------------------------
void GameUI_LoadPlayerPortraitsAndVoices() {
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 56; ++j) {
            game_ui_player_faces[i][j] = assets->getIcon(
                fmt::format("{}{:02}", pPlayerPortraitsNames[pParty->pCharacters[i].uCurrentFace], j + 1));
        }
    }

    game_ui_player_face_eradicated =
        assets->getIcon("ERADCATE");
    game_ui_player_face_dead = assets->getIcon("DEAD");
    /*
        if (SoundSetAction[24][0])
        {
            for (unsigned i = 0; i < 4; ++i)
            {
                pSoundList->LoadSound(2 * (SoundSetAction[24][0] + 50 *
       pParty->pCharacters[i].uVoiceID) + 4998, 0); pSoundList->LoadSound(2 *
       (SoundSetAction[24][0] + 50 * pParty->pCharacters[i].uVoiceID) + 4999, 0);
            }
        }
    */
}

//----- (00491DE7) --------------------------------------------------------
void GameUI_ReloadPlayerPortraits(int player_id, int face_id) {  // the transition from the zombies to the normal state
    for (unsigned i = 0; i <= 55; ++i) {
        auto filename =
            fmt::format("{}{:02}", pPlayerPortraitsNames[face_id], i + 1);
        game_ui_player_faces[player_id][i] =
            assets->getIcon(filename);
    }
}

//----- (00414D24) --------------------------------------------------------
static Color GameMenuUI_GetKeyBindingColor(InputAction action) {
    if (currently_selected_action_for_binding == action) {
        // TODO(pskelton): #time check tickcount usage here
        if (platform->tickCount() % 1000 < 500) {
            return ui_gamemenu_keys_key_selection_blink_color_1;
        } else {
            return ui_gamemenu_keys_key_selection_blink_color_2;
        }
    } else if (key_map_conflicted.contains(action)) {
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

GUIWindow_GameKeyBindings::GUIWindow_GameKeyBindings() : GameScreenOverlay(WINDOW_KEY_MAPPING_OPTIONS, CHARACTERS_INACTIVE) {
    setModal(true);
    setViewFrameStyle(VIEW_FRAME_STONE);
    game_ui_options_controls[0] = assets->getIcon("optkb");
    game_ui_options_controls[1] = assets->getIcon("optkb_h");
    game_ui_options_controls[2] = assets->getIcon("resume1");
    game_ui_options_controls[3] = assets->getIcon("optkb_1");
    game_ui_options_controls[4] = assets->getIcon("optkb_2");
    view().setBackground(game_ui_options_controls[0]);

    setUpMenuButton(&_return, "KeyBinding_Return", INPUT_ACTION_INVALID, "");
    _return.clicked().connect(this, [this] { escape(); });
    _return.setSize({214, 40});
    view().addChild(&_return, {233, 294});
    setUpMenuButton(&_page2, "", INPUT_ACTION_INVALID, "");
    _page2.setSize({108, 20});
    view().addChild(&_page2, {119, 294});
    setUpMenuButton(&_page1, "", INPUT_ACTION_INVALID, "");
    _page1.setSize({108, 20});
    view().addChild(&_page1, {11, 294}); // Wins the column it shares with the second page's button.
    setUpMenuButton(&_options, "", INPUT_ACTION_INVALID, "");
    _options.setSize({108, 20});
    view().addChild(&_options, {11, 316});
    setUpMenuButton(&_default, "KeyBinding_Default", INPUT_ACTION_INVALID, "");
    _default.setSize({108, 20});
    view().addChild(&_default, {119, 316}); // Wins the column it shares with the options button.
    for (Button *button : {&_return, &_page1, &_page2, &_default, &_options})
        addWidgetButton(button);
    _page1.setCheckedImage(game_ui_options_controls[3]);
    _page2.setCheckedImage(game_ui_options_controls[4]);
    _page1.clicked().connect(this, [this] { showPage(0); });
    _page2.clicked().connect(this, [this] { showPage(1); });
    view().setWheelButtons(&_page1, &_page2);
    _options.clicked().connect(this, [] { openMenuPage<GUIWindow_GameOptions>(SCREEN_OPTIONS); });
    _default.clicked().connect(this, [] {
        curr_key_map = keyboardActionMapping->defaultKeybindings(KEYBINDINGS_CONFIGURABLE);
        keyboardActionMapping->applyKeybindings(curr_key_map);
        key_map_conflicted.clear();
        pAudioPlayer->playUISound(SOUND_chimes);
    });

    // The art has a cell for each action's name and its key, 19 units high on a pitch of 21. A key's cell is its
    // button, and the names sit 4 units inside their cells.
    for (int i = 0; i < 2 * ROWS; i++) {
        int column = i / ROWS;
        int row = i % ROWS;
        Pointi actionCell(11 + 223 * column, 134 + 21 * row);
        Pointi keyCell(115 + 223 * column, 134 + 21 * row);
        setUpMenuButton(&_keys[i], "", INPUT_ACTION_INVALID, "");
        _keys[i].setSize({110, 19});
        view().addChild(&_keys[i], keyCell);
        addWidgetButton(&_keys[i]);
        _keys[i].clicked().connect(this, [this, i] { changeKey(i); });

        for (Label *label : {&_actionNames[i], &_keyNames[i]}) {
            label->setFont(assets->pFontLucida.get());
            label->setFixedHeight(19);
        }
        view().addChild(&_actionNames[i], actionCell + Pointi(4, 0));
        view().addChild(&_keyNames[i], keyCell + Pointi(4, 0));
    }

    currently_selected_action_for_binding = INPUT_ACTION_INVALID;
    showPage(0);

    key_map_conflicted.clear();
    curr_key_map = keyboardActionMapping->currentKeybindings(KEYBINDINGS_CONFIGURABLE);
}

GUIWindow_GameKeyBindings::~GUIWindow_GameKeyBindings() = default;

void GUIWindow_GameKeyBindings::showPage(int page) {
    _page = page;
    _page1.setChecked(page == 0);
    _page2.setChecked(page == 1);
}

void GUIWindow_GameKeyBindings::changeKey(int index) {
    if (currently_selected_action_for_binding != INPUT_ACTION_INVALID) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    currently_selected_action_for_binding = static_cast<InputAction>(_page * 2 * ROWS + index);
    keyboardInputHandler->StartTextInput(TEXT_INPUT_TEXT, 1, this);
}

//----- (004142D3) --------------------------------------------------------
void GUIWindow_GameKeyBindings::Update() {
    if (pGUIWindow_CurrentMenu->keyboard_input_status == WINDOW_INPUT_CONFIRMED) {
        InputAction action = currently_selected_action_for_binding;
        PlatformKey newKey = keyboardInputHandler->LastPressedKey();
        curr_key_map[action] = newKey;

        engine->_statusBar->clearAll();

        key_map_conflicted.clear();

        bool anyConflicts = false;
        for (auto x : curr_key_map) {
            for (auto y : curr_key_map) {
                if (x.first != y.first && x.second == y.second) {
                    key_map_conflicted.insert(x.first);
                    key_map_conflicted.insert(y.first);
                    anyConflicts = true;
                }
            }
        }

        if (anyConflicts) {
            engine->_statusBar->setEvent(LSTR_KEY_CONFLICT);
        } else {
            engine->_statusBar->clearAll();
        }

        keyboardInputHandler->EndTextInput();
        currently_selected_action_for_binding = INPUT_ACTION_INVALID;
    }

    int firstAction = _page * 2 * ROWS;
    for (int i = 0; i < 2 * ROWS; i++) {
        InputAction action = static_cast<InputAction>(firstAction + i);
        _actionNames[i].setText(GetDisplayName(action));
        _actionNames[i].setColor(ui_gamemenu_keys_action_name_color);
        _keyNames[i].setText(GetDisplayName(curr_key_map[action]));
        _keyNames[i].setColor(GameMenuUI_GetKeyBindingColor(action));
    }

    GameScreenOverlay::Update();
}

bool GUIWindow_GameKeyBindings::escape() {
    bool hasConflicts = !key_map_conflicted.empty();

    if (hasConflicts) {
        pAudioPlayer->playUISound(SOUND_error);
        return true; // deny to exit options until all key conflicts are solved
    } else {
        keyboardActionMapping->applyKeybindings(curr_key_map);
    }

    returnToGameMenu(); // Destroys this window.
    return true;
}

GUIWindow_GameVideoOptions::GUIWindow_GameVideoOptions() : GameScreenOverlay(WINDOW_VIDEO_OPTIONS, CHARACTERS_INACTIVE) {
    setModal(true);
    setViewFrameStyle(VIEW_FRAME_STONE);
    // -------------------------------------
    // GameMenuUI_OptionsVideo_Load --- part
    game_ui_menu_options_video_background = assets->getIcon("optvid");
    game_ui_menu_options_video_bloodsplats = assets->getIcon("opvdH-bs");
    game_ui_menu_options_video_coloredlights = assets->getIcon("opvdH-cl");
    game_ui_menu_options_video_tinting = assets->getIcon("opvdH-tn");

    game_ui_menu_options_video_gamma_positions[0] = assets->getIcon("convol10");
    game_ui_menu_options_video_gamma_positions[1] = assets->getIcon("convol20");
    game_ui_menu_options_video_gamma_positions[2] = assets->getIcon("convol30");
    game_ui_menu_options_video_gamma_positions[3] = assets->getIcon("convol40");
    game_ui_menu_options_video_gamma_positions[4] = assets->getIcon("convol50");
    game_ui_menu_options_video_gamma_positions[5] = assets->getIcon("convol60");
    game_ui_menu_options_video_gamma_positions[6] = assets->getIcon("convol70");
    game_ui_menu_options_video_gamma_positions[7] = assets->getIcon("convol80");
    game_ui_menu_options_video_gamma_positions[8] = assets->getIcon("convol90");
    game_ui_menu_options_video_gamma_positions[9] = assets->getIcon("convol00");
    view().setBackground(game_ui_menu_options_video_background);

    setUpMenuButton(&_return, "VideoOptions_Return", INPUT_ACTION_INVALID, "");
    _return.clicked().connect(this, [this] { escape(); });
    _return.setSize({214, 40});
    view().addChild(&_return, {233, 294});

    setUpMenuButton(&_gammaLeft, "", INPUT_ACTION_INVALID, "");
    _gammaLeft.setSize({17, 17});
    _gammaLeft.setPressedImage(options_menu_skin.uTextureID_ArrowLeft);
    _gammaLeft.setAutoRepeat(true);
    view().addChild(&_gammaLeft, {13, 153});
    setUpMenuButton(&_gamma, "", INPUT_ACTION_INVALID, "");
    _gamma.setSize({170, 17});
    _gamma.setStepWidth(17);
    _gamma.setMaximum(9);
    bindSlider(this, &_gamma, engine->config->graphics.Gamma);
    view().addChild(&_gamma, {34, 152});
    setUpMenuButton(&_gammaRight, "", INPUT_ACTION_INVALID, "");
    _gammaRight.setSize({17, 17});
    _gammaRight.setPressedImage(options_menu_skin.uTextureID_ArrowRight);
    _gammaRight.setAutoRepeat(true);
    view().addChild(&_gammaRight, {205, 153});
    _gammaLeft.clicked().connect(this, [this] { _gamma.stepBy(-1); });
    _gammaRight.clicked().connect(this, [this] { _gamma.stepBy(1); });
    _gamma.valueEdited().connect(this, [] {
        pAudioPlayer->playUISound(SOUND_ClickMovingSelector);
        gamma_preview_image = GraphicsImage::Create(render->MakeViewportScreenshot(155, 117));
    });

    struct Toggle {
        Button *button;
        std::string_view id;
        const std::shared_ptr<GraphicsImage> &image;
        int y;
    };
    for (const Toggle &toggle : {Toggle{&_bloodSplats, "VideoOptions_BloodSplats", game_ui_menu_options_video_bloodsplats, 272},
                                 Toggle{&_coloredLights, "VideoOptions_ColoredLights", game_ui_menu_options_video_coloredlights, 294},
                                 Toggle{&_tinting, "VideoOptions_Tinting", game_ui_menu_options_video_tinting, 316}}) {
        setUpMenuButton(toggle.button, toggle.id, INPUT_ACTION_INVALID, "");
        toggle.button->setSize({214, 18});
        toggle.button->setCheckedImage(toggle.image, {1, 1}); // The art of an effect that's on sits a unit inside.
        view().addChild(toggle.button, {11, toggle.y});
    }
    bindToggle(this, &_bloodSplats, engine->config->graphics.BloodSplats);
    bindToggle(this, &_coloredLights, engine->config->graphics.ColoredLights);
    bindToggle(this, &_tinting, engine->config->graphics.Tinting);

    for (Button *button : std::initializer_list<Button *>{&_return, &_gammaLeft, &_gamma, &_gammaRight, &_bloodSplats,
                                                         &_coloredLights, &_tinting})
        addWidgetButton(button);

    view().addChild(&_gammaPreview, {266, 161});

    _gammaText.setFont(assets->pFontSmallnum.get());
    _gammaText.setWordWrap(true);
    _gammaText.setFixedWidth(211);
    _gammaText.setAlignment(LABEL_ALIGN_CENTER);
    _gammaText.setColor(ui_gamemenu_video_gamma_title_color);
    _gammaText.setText(localization->str(LSTR_GAMMA_CONTROLS_THE_RELATIVE_BRIGHTNESS));
    view().addChild(&_gammaText, {14, 182});

    // update gamma preview
    gamma_preview_image = GraphicsImage::Create(render->MakeViewportScreenshot(155, 117));
}

GUIWindow_GameVideoOptions::~GUIWindow_GameVideoOptions() = default;

//----- (00414D9A) --------------------------------------------------------
void GUIWindow_GameVideoOptions::Update() {
    _gamma.setThumb(game_ui_menu_options_video_gamma_positions[_gamma.value()], {0, 2});
    _gammaPreview.setImage(gamma_preview_image);

    GameScreenOverlay::Update();
}

bool GUIWindow_GameVideoOptions::escape() {
    returnToGameMenu(); // Destroys this window.
    return true;
}

OptionsMenuSkin options_menu_skin;  // 507C60

GUIWindow_GameOptions::GUIWindow_GameOptions() : GameScreenOverlay(WINDOW_GAME_OPTIONS, CHARACTERS_INACTIVE) {
    setModal(true);
    setViewFrameStyle(VIEW_FRAME_STONE);
    options_menu_skin.uTextureID_Background = assets->getIcon("ControlBG");
    options_menu_skin.uTextureID_TurnSpeed[2] = assets->getIcon("con_16x");
    options_menu_skin.uTextureID_TurnSpeed[1] = assets->getIcon("con_32x");
    options_menu_skin.uTextureID_TurnSpeed[0] = assets->getIcon("con_Smoo");
    options_menu_skin.uTextureID_ArrowLeft = assets->getIcon("con_ArrL");
    options_menu_skin.uTextureID_ArrowRight = assets->getIcon("con_ArrR");
    options_menu_skin.uTextureID_SoundLevels[0] = assets->getIcon("convol10");
    options_menu_skin.uTextureID_SoundLevels[1] = assets->getIcon("convol20");
    options_menu_skin.uTextureID_SoundLevels[2] = assets->getIcon("convol30");
    options_menu_skin.uTextureID_SoundLevels[3] = assets->getIcon("convol40");
    options_menu_skin.uTextureID_SoundLevels[4] = assets->getIcon("convol50");
    options_menu_skin.uTextureID_SoundLevels[5] = assets->getIcon("convol60");
    options_menu_skin.uTextureID_SoundLevels[6] = assets->getIcon("convol70");
    options_menu_skin.uTextureID_SoundLevels[7] = assets->getIcon("convol80");
    options_menu_skin.uTextureID_SoundLevels[8] = assets->getIcon("convol90");
    options_menu_skin.uTextureID_SoundLevels[9] = assets->getIcon("convol00");
    options_menu_skin.uTextureID_FlipOnExit = assets->getIcon("option04");
    options_menu_skin.uTextureID_AlwaysRun = assets->getIcon("option03");
    options_menu_skin.uTextureID_ShowDamage = assets->getIcon("option02");
    options_menu_skin.uTextureID_WalkSound = assets->getIcon("option01");

    view().setBackground(game_ui_menu_options);
    _background.setImage(options_menu_skin.uTextureID_Background);
    view().addChild(&_background, {0, 124});

    std::array<int, 3> turnSpeeds = {128, 64, 0};
    std::array<int, 3> turnSpeedX = {14, 85, 156};
    for (int i = 0; i < 3; i++) {
        setUpMenuButton(&_turnSpeeds[i], "", INPUT_ACTION_INVALID, "");
        _turnSpeeds[i].setSize(options_menu_skin.uTextureID_TurnSpeed[2 - i]->size());
        _turnSpeeds[i].setCheckedImage(options_menu_skin.uTextureID_TurnSpeed[2 - i]);
        view().addChild(&_turnSpeeds[i], {turnSpeedX[i], 262});
        _turnSpeeds[i].clicked().connect(this, [speed = turnSpeeds[i]] {
            if (speed)
                pParty->_viewYaw = speed * pParty->_viewYaw / speed;
            engine->config->settings.TurnSpeed.setValue(speed);
        });
    }
    auto checkTurnSpeed = [this](int speed) {
        int selected = speed == 128 ? 0 : speed == 64 ? 1 : 2;
        for (int i = 0; i < 3; i++)
            _turnSpeeds[i].setChecked(i == selected);
    };
    checkTurnSpeed(engine->config->settings.TurnSpeed.value());
    engine->config->settings.TurnSpeed.changed().connect(this, [checkTurnSpeed] {
        checkTurnSpeed(engine->config->settings.TurnSpeed.value());
    });

    struct Toggle {
        Button *button;
        std::string_view id;
        const std::shared_ptr<GraphicsImage> &image;
        Pointi position;
    };
    for (const Toggle &toggle : {Toggle{&_walkSound, "GameOptions_WalkSound", options_menu_skin.uTextureID_WalkSound, {12, 295}},
                                 Toggle{&_showDamage, "GameOptions_ShowDamage", options_menu_skin.uTextureID_ShowDamage, {120, 295}},
                                 Toggle{&_alwaysRun, "GameOptions_AlwaysRun", options_menu_skin.uTextureID_AlwaysRun, {12, 317}},
                                 Toggle{&_flipOnExit, "GameOptions_FlipOnExit", options_menu_skin.uTextureID_FlipOnExit, {120, 317}}}) {
        setUpMenuButton(toggle.button, toggle.id, INPUT_ACTION_INVALID, "");
        toggle.button->setSize(toggle.image->size());
        toggle.button->setCheckedImage(toggle.image);
        view().addChild(toggle.button, toggle.position);
    }
    bindToggle(this, &_walkSound, engine->config->settings.WalkSound);
    bindToggle(this, &_showDamage, engine->config->settings.ShowHits);
    bindToggle(this, &_alwaysRun, engine->config->settings.AlwaysRun);
    bindToggle(this, &_flipOnExit, engine->config->settings.FlipOnExit);

    struct Volume {
        VolumeControl *control;
        std::string_view id;
        ConfigEntry<int> &level;
        int y;
    };
    for (const Volume &volume : {Volume{&_sound, "GameOptions_SoundVolume", engine->config->settings.SoundLevel, 154},
                                 Volume{&_music, "GameOptions_MusicVolume", engine->config->settings.MusicLevel, 208},
                                 Volume{&_voice, "GameOptions_VoiceVolume", engine->config->settings.VoiceLevel, 262}}) {
        VolumeControl &control = *volume.control;
        setUpMenuButton(&control.track, volume.id, INPUT_ACTION_INVALID, "");
        control.track.setSize({172, 17});
        control.track.setStepWidth(17);
        control.track.setMaximum(9);
        bindSlider(this, &control.track, volume.level);
        view().addChild(&control.track, {255, volume.y}); // The right arrow wins the column they share.
        setUpMenuButton(&control.left, "", INPUT_ACTION_INVALID, "");
        control.left.setSize({16, 16});
        control.left.setPressedImage(options_menu_skin.uTextureID_ArrowLeft);
        control.left.setAutoRepeat(true);
        view().addChild(&control.left, {235, volume.y});
        setUpMenuButton(&control.right, "", INPUT_ACTION_INVALID, "");
        control.right.setSize({16, 16});
        control.right.setPressedImage(options_menu_skin.uTextureID_ArrowRight);
        control.right.setAutoRepeat(true);
        view().addChild(&control.right, {427, volume.y});
        control.left.clicked().connect(this, [&control] { control.track.stepBy(-1); });
        control.right.clicked().connect(this, [&control] { control.track.stepBy(1); });
    }
    _sound.track.valueEdited().connect(this, [](int level) {
        pAudioPlayer->SetMasterVolume(level);
        pAudioPlayer->playExclusiveSound(SOUND_church);
    });
    _music.track.valueEdited().connect(this, [](int level) {
        pAudioPlayer->SetMusicVolume(level);
        pAudioPlayer->playSound(SOUND_hurp, SOUND_MODE_MUSIC);
    });
    _voice.track.valueEdited().connect(this, [](int level) {
        pAudioPlayer->SetVoiceVolume(level);
        if (level > 0)
            pAudioPlayer->playSound(SOUND_hf445a, SOUND_MODE_SPEECH);
    });

    setUpMenuButton(&_return, "GameOptions_Return", INPUT_ACTION_INVALID, localization->str(LSTR_RETURN_TO_GAME));
    _return.clicked().connect(this, [this] { escape(); });
    _return.setSize({214, 40});
    view().addChild(&_return, {233, 294});
    setUpMenuButton(&_keyBindings, "GameOptions_KeyBindings", INPUT_ACTION_PASS, "");
    _keyBindings.setSize({214, 40});
    view().addChild(&_keyBindings, {11, 132});
    setUpMenuButton(&_video, "GameOptions_Video", INPUT_ACTION_OPEN_OPTIONS, "");
    _video.setSize({214, 40});
    view().addChild(&_video, {11, 186});
    _keyBindings.clicked().connect(this, [] { openMenuPage<GUIWindow_GameKeyBindings>(SCREEN_KEYBOARD_OPTIONS); });
    _video.clicked().connect(this, [] { openMenuPage<GUIWindow_GameVideoOptions>(SCREEN_VIDEO_OPTIONS); });

    for (Button &button : _turnSpeeds)
        addWidgetButton(&button);
    for (Button *button : {&_walkSound, &_showDamage, &_alwaysRun, &_flipOnExit})
        addWidgetButton(button);
    for (VolumeControl *control : {&_sound, &_music, &_voice})
        for (Button *button : std::initializer_list<Button *>{&control->left, &control->right, &control->track})
            addWidgetButton(button);
    for (Button *button : {&_return, &_keyBindings, &_video})
        addWidgetButton(button);
}

GUIWindow_GameOptions::~GUIWindow_GameOptions() = default;

void GUIWindow_GameOptions::Update() {
    for (VolumeControl *control : {&_sound, &_music, &_voice})
        control->track.setThumb(options_menu_skin.uTextureID_SoundLevels[control->track.value()], {2, 0});

    GameScreenOverlay::Update();
}

bool GUIWindow_GameOptions::escape() {
    returnToGameMenu(); // Destroys this window.
    return true;
}

void GameUI_OnPlayerPortraitLeftClick(int uPlayerID) {
    Character *player = &pParty->pCharacters[uPlayerID];
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        if (std::optional<Pointi> pos = player->inventory.findSpace(pParty->pPickedItem)) {
            player->inventory.add(*pos, pParty->takeHoldingItem());
            return;
        }

        if (!player->CanAct())
            player = &pParty->activeCharacter();
        if (player->CanAct() || !pParty->activeCharacter().CanAct())
            player->playReaction(SPEECH_NO_ROOM);
    }

    if (current_screen_type == SCREEN_GAME) {
        if (pParty->hasActiveCharacter()) {
            if (pParty->activeCharacterIndex() != uPlayerID) {
                if (player->timeToRecovery || !player->CanAct())
                    return;

                pParty->setActiveCharacterIndex(uPlayerID);
                return;
            }
            pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_CharacterRecord>(SCREEN_CHARACTERS);
            return;
        }
        return;
    }

    if (current_screen_type == SCREEN_SPELL_BOOK)
        return;

    if (current_screen_type == SCREEN_CHEST) {
        if (pParty->activeCharacterIndex() == uPlayerID) {
            setCharacterScreenPage(WINDOW_CHARACTER_INVENTORY); // The chest's inventory counts as the character screen's inventory page.
            current_screen_type = SCREEN_CHEST_INVENTORY;
            return;
        }
        if (player->timeToRecovery)
            return;
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }
    if (current_screen_type != SCREEN_HOUSE) {
        if (current_screen_type == SCREEN_SHOP_INVENTORY || current_screen_type == SCREEN_CHEST_INVENTORY) {
            pParty->setActiveCharacterIndex(uPlayerID);
            return;
        }
        if (current_screen_type != SCREEN_CHEST_INVENTORY) {
            pParty->setActiveCharacterIndex(uPlayerID);
            return;
        }
        if (pParty->activeCharacterIndex() == uPlayerID) {
            setCharacterScreenPage(WINDOW_CHARACTER_INVENTORY); // The chest's inventory counts as the character screen's inventory page.
            current_screen_type = SCREEN_CHEST_INVENTORY;
            pParty->setActiveCharacterIndex(uPlayerID);
            return;
        }
        if (player->timeToRecovery)
            return;
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }
    if (window_SpeakInHouse->keyboard_input_status == WINDOW_INPUT_IN_PROGRESS)
        return;

    if (pParty->activeCharacterIndex() != uPlayerID) {
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }

    if (window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_STANDARD ||
        window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL) {
        pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_CharacterRecord>(SCREEN_SHOP_INVENTORY, WINDOW_CHARACTER_INVENTORY);
        return;
    }
}

void GameUI_WritePointedObjectStatusString() {
    // GUIWindow *pWindow;                // edi@7
    int invmatrixindex;                // eax@41
    // int v16;                           // ecx@46
    Vis_PIDAndDepth pickedObject;        // eax@55
    signed int pickedObjectID = 0;     // ecx@63
    BLVFace *pFace;                    // eax@69
    int pX;                   // [sp+D4h] [bp-Ch]@1
    int pY;                   // [sp+D8h] [bp-8h]@1

    // int testing;

    Pointi mousePos = mouse->position();
    pX = mousePos.x;
    pY = mousePos.y;
    Sizei renDims = render->presentedUiTransform().size;
    if (pX < 0 || pX > renDims.w - 1 || pY < 0 || pY > renDims.h - 1)
        return;

    relayoutPresentedGui();
    if (Gui *gui = Gui::active()) {
        GUIWindow *top = topScreenWindow();
        if (top && top->gui() == gui) {
            if (std::string hint = gui->hint(mousePos); !hint.empty()) {
                engine->_statusBar->setPermanent(hint);
                uLastPointedObjectID = Pid::dummy();
                return;
            }
        }
    }

    if (current_screen_type != SCREEN_GAME) {
        Pointi legacyMouse = GameUI_LegacyPoint(mousePos); // The vanilla code below works in vanilla coordinates.
        pX = legacyMouse.x;
        pY = legacyMouse.y;
        renDims = LEGACY_UI_SIZE;
    }

    if (current_screen_type == SCREEN_GAME) {
        if (pX <= pViewport.x + pViewport.w - 2 && pY <= pViewport.y + pViewport.h - 3) {
            if (!pViewport.contains(Pointi(pX, pY))) {
                if (uLastPointedObjectID)
                    engine->_statusBar->clearPermanent();
                uLastPointedObjectID = Pid();
                return;
            }

            Vis_PIDAndDepth pickedObject = engine->PickMouseForInfo();
            pickedObjectID = (signed)pickedObject.pid.id();
            if (pickedObject.pid.type() == OBJECT_Sprite) {
                if (pObjectTable->pObjects[pSpriteObjects[pickedObjectID].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE) {
                    engine->_statusBar->clearPermanent();
                    uLastPointedObjectID = Pid();
                    return;
                }
                if (pickedObject.depth >= engine->config->gameplay.MouseInteractionDepth.value() || pParty->pPickedItem.itemId != ITEM_NULL) {
                    engine->_statusBar->setPermanent(pSpriteObjects[pickedObjectID].containing_item.GetDisplayName());
                } else {
                    engine->_statusBar->setPermanent(LSTR_GET_S, pSpriteObjects[pickedObjectID].containing_item.GetDisplayName());
                }  // intentional fallthrough
            } else if (pickedObject.pid.type() == OBJECT_Decoration) {
                if (!pLevelDecorations[pickedObjectID].uEventID) {
                    std::string pText;                 // ecx@79
                    if (pLevelDecorations[pickedObjectID].IsInteractive()) {
                        pText = pNPCTopics[engine->_persistentVariables.decorVars[pLevelDecorations[pickedObjectID].eventVarId] + 380].pTopic; // 380 is the MM7 dispatch base, see EVENT_ChangeEvent.
                    } else {
                        pText = pDecorationTable->decoration(pLevelDecorations[pickedObjectID].uDecorationDescID)->hint;
                    }
                    engine->_statusBar->setPermanent(pText);
                } else {
                    std::string hintString = getEventHintString(pLevelDecorations[pickedObjectID].uEventID);
                    if (!hintString.empty())
                        engine->_statusBar->setPermanent(hintString);
                }  // intentional fallthrough
            } else if (pickedObject.pid.type() == OBJECT_Face) {
                if (pickedObject.depth < engine->config->gameplay.MouseInteractionDepth.value()) {
                    std::string newString;
                    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR) {
                        const BLVFace &face = pOutdoor->faces[pickedObject.pid.id()];
                        short triggeredId = face.eventId;
                        if (triggeredId != 0)
                            newString = getEventHintString(face.eventId);
                    } else {
                        pFace = &pIndoor->faces[pickedObjectID];
                        if (pFace->attributes & FACE_INDICATE) {
                            unsigned short eventId = pFace->eventId;
                            if (eventId != 0)
                                newString = getEventHintString(eventId);
                        }
                    }
                    if (!newString.empty()) {
                        engine->_statusBar->setPermanent(newString);
                        uLastPointedObjectID = pickedObject.pid;
                        return;
                    }
                }
                engine->_statusBar->clearPermanent();
                uLastPointedObjectID = Pid();
                return;
            } else if (pickedObject.pid.type() == OBJECT_Actor) {
                engine->_statusBar->setPermanent(pActors[pickedObjectID].GetDisplayName());
            }
            if (!pickedObject.pid && uLastPointedObjectID)
                engine->_statusBar->clearPermanent();
            uLastPointedObjectID = pickedObject.pid;
            return;
        }
    } else if (current_screen_type == SCREEN_CHEST) {
        if (pX <= (renDims.w - 1) * 0.73125 &&
            pY <= (renDims.h - 1) * 0.73125) {  // if in chest area
            if (Chest::ChestUI_WritePointedObjectStatusString()) {
                return;
            } else if (uLastPointedObjectID) {  // not found so reset
                engine->_statusBar->clearPermanent();
            }
            uLastPointedObjectID = Pid();
            return;
        }
    } else {
        // if (pX <= (window->GetWidth() - 1) * 0.73125 && pY <=
        // (window->GetHeight() - 1) * 0.73125) {
        if (current_screen_type == SCREEN_CHARACTERS) {
            if (characterRecord()->page() == WINDOW_CHARACTER_INVENTORY) {
                if (pParty->hasActiveCharacter() && pY > 0 && pY < 350 && pX >= 13 &&
                    pX <= 462) {  // inventory poitned
                    // inventoryYCoord = (pY - 17) / 32;
                    // inventoryXCoord = (pX - 14) / 32;
                    // invMatrixIndex = inventoryXCoord + (INVETORYSLOTSWIDTH *
                    // inventoryYCoord);
                    Pointi gridPos = mapToInventoryGrid(Pointi(pX, pY), Pointi(14, 17));

                    // if (mouse.x <= 13 || mouse.x >= 462)
                    // return;
                    // testing =
                    // pParty->activeCharacter().GetItemIDAtInventoryIndex(invmatrixindex);
                    InventoryEntry pItemGen =
                        pParty->activeCharacter().inventory.entry(gridPos);

                    // TODO(captainurist): get rid of this std::to_underlying cast.
                    if (pItemGen) pickedObjectID = std::to_underlying(pItemGen->itemId);
                    // if (!pItemID)
                    // return;
                    // item =
                    // &pParty->activeCharacter().pInventoryItemList[pItemID -
                    // 1];

                    // v14 = render->pActiveZBuffer[pX +
                    // pSRZBufferLineOffsets[pY]];
                    if (pickedObjectID == 0 || pickedObjectID == -65536 ||
                        pickedObjectID >= 5000) {
                        if (uLastPointedObjectID)
                            engine->_statusBar->clearPermanent();
                        uLastPointedObjectID = Pid();
                        // return;
                    } else {
                        engine->_statusBar->setPermanent(pItemGen->GetDisplayName());
                        uLastPointedObjectID = Pid::dummy();
                        return;
                    }
                }
            }
        }

        // else if inventory

        for (GUIWindow *pWindow : lWindowList) {
            // ?? if we get here nothing is curos over??
            if (uLastPointedObjectID)  // not found so reset
                engine->_statusBar->clearPermanent();
            uLastPointedObjectID = Pid();

            if (pWindow->frameRect.h == 480)
                return; // A full-screen window covers the ones behind it.
        }
        // The game never gets to this point even in the original. It's also
        // bugged(neither branch displays anything).
        // TODO(_) fix these and move them up before the window check loop.

        // gets here when glitched

        /* if (current_screen_type == SCREEN_HOUSE)  // this is required
        when displaying inventory in a house/shop??
        {
        if (window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_BUY_STANDARD
        || (v16 = render->pActiveZBuffer[pX + pSRZBufferLineOffsets[pY]], v16 ==
        0)
        || v16 == -65536)
        {
        if (uLastPointedObjectID != 0)
        {
        engine->_statusBar->clearPermanent();
        }
        uLastPointedObjectID = 0;
        return;
        }
        pItemGen = (ItemGen *)((char *)&pParty->pPickedItem + 36 * (v16 + 12 *
        (unsigned int)window_SpeakInHouse->ptr_1C) + 4);
        engine->_statusBar->setPermanent(pItemGen->GetDisplayName());
        engine->_statusBar->clearPermanent();
        uLastPointedObjectID = 0;
        return;
        }
        */

        //}
    }

    if (uLastPointedObjectID)
        engine->_statusBar->clearPermanent();
    uLastPointedObjectID = Pid();
}

//----- (004178FE) --------------------------------------------------------
Color UI_GetHealthManaAndOtherQualitiesStringColor(int actual_value,
                                                          int base_value) {
    uint16_t R, G, B;

    if (actual_value == base_value) {
        return colorTable.White; // Default - white.
    } else if (actual_value < base_value) {
        if (100 * actual_value / base_value >=
            25) {  // Yellow( current_pos > 1/4 )
            R = 255, G = 255, B = 100;
        } else {  // Red( current_pos < 1/4 )
            R = 255, G = 0, B = 0;
        }
    } else {  // Green
        R = 0, G = 255, B = 0;
    }

    return Color(R, G, B);
}

//----- (00417939) --------------------------------------------------------
Color GetConditionDrawColor(Condition uConditionIdx) {
    switch (uConditionIdx) {
        case CONDITION_ZOMBIE:
        case CONDITION_GOOD:
            return ui_character_condition_normal_color;

        case CONDITION_CURSED:
        case CONDITION_WEAK:
        case CONDITION_FEAR:
        case CONDITION_DRUNK:
        case CONDITION_INSANE:
        case CONDITION_POISON_WEAK:
        case CONDITION_DISEASE_WEAK:
            return ui_character_condition_light_color;

        case CONDITION_SLEEP:
        case CONDITION_POISON_MEDIUM:
        case CONDITION_DISEASE_MEDIUM:
        case CONDITION_PARALYZED:
        case CONDITION_UNCONSCIOUS:
            return ui_character_condition_moderate_color;

        case CONDITION_POISON_SEVERE:
        case CONDITION_DISEASE_SEVERE:
        case CONDITION_DEAD:
        case CONDITION_PETRIFIED:
        case CONDITION_ERADICATED:
            return ui_character_condition_severe_color;
        default:
            assert(false);
            return Color();
    }
}

//----- (00495430) --------------------------------------------------------
std::string GetReputationString(int reputation) {
    if (reputation >= 25) {
        return localization->str(LSTR_REPUTATION_HATED);
    } else if (reputation >= 6) {
        return localization->str(LSTR_REPUTATION_UNFRIENDLY);
    } else if (reputation >= -5) {
        return localization->str(LSTR_REPUTATION_NEUTRAL);
    } else if (reputation >= -24) {
        return localization->str(LSTR_REPUTATION_FRIENDLY);
    } else {
        return localization->str(LSTR_REPUTATION_LIKED);
    }
}

