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
#include "Engine/Graphics/BSPModel.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/AtlasLayout.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIWindow.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/Books/LloydsBook.h"
#include "GUI/UI/BuffIconRedraw.h"
#include "GUI/UI/Books/TownPortalBook.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UISpellbook.h"

#include "Io/InputEnumFunctions.h"
#include "Io/Mouse.h"

#include "Core/Serialization/PlatformKeySerialization.h"

#include "Utility/Math/TrigLut.h"
#include "Utility/String/Ascii.h"

#include "Library/Logger/Logger.h"

std::array<int, 4> pHealthBarPos = {{23, 138, 251, 366}}; // was 22, 137
std::array<int, 4> pManaBarPos = {{102, 217, 331, 447}};
extern const int pHealthManaBarYPos = 402;

std::array<unsigned int, 2> pHiredNPCsIconsOffsetsX = {{489, 559}};
std::array<unsigned int, 2> pHiredNPCsIconsOffsetsY = {{152, 152}};

std::array<Pointi, 14> pPartySpellbuffsUI_XYs = {{
    {477, 247},
    {497, 247},
    {522, 247},
    {542, 247},
    {564, 247},
    {581, 247},
    {614, 247},
    {477, 279},
    {497, 279},
    {522, 279},
    {542, 279},
    {564, 279},
    {589, 279},
    {612, 279}
}};

std::array<uint8_t, 14> pPartySpellbuffsUI_smthns = {
    {14, 1, 10, 4, 7, 2, 9, 3, 6, 15, 8, 3, 12, 0}};

std::array<PartyBuff, 14> spellBuffsAtRightPanel = {
    {PARTY_BUFF_FEATHER_FALL, PARTY_BUFF_RESIST_FIRE, PARTY_BUFF_RESIST_AIR,
     PARTY_BUFF_RESIST_WATER, PARTY_BUFF_RESIST_MIND, PARTY_BUFF_RESIST_EARTH,
     PARTY_BUFF_RESIST_BODY, PARTY_BUFF_HEROISM, PARTY_BUFF_HASTE,
     PARTY_BUFF_SHIELD, PARTY_BUFF_STONE_SKIN, PARTY_BUFF_PROTECTION_FROM_MAGIC,
     PARTY_BUFF_IMMOLATION, PARTY_BUFF_DAY_OF_GODS}};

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

static bool bookFlashState = false;
static Time bookFlashTimer;

extern InputAction currently_selected_action_for_binding;  // 506E68
extern std::unordered_set<InputAction> key_map_conflicted;  // 506E6C
extern std::unordered_map<InputAction, PlatformKey> curr_key_map;


/**
 * @param button                        Button to set up.
 * @param id                            Id for tests, or empty.
 * @param message                       Message the button posts.
 * @param param                         Parameter of the message.
 * @param action                        Hotkey action.
 * @param hint                          Status bar text.
 */
static void setUpMenuButton(Button *button, std::string_view id, UIMessageType message, int param, InputAction action,
                            std::string_view hint) {
    button->setId(std::string(id));
    button->setMessage(message, param);
    button->setAction(action);
    button->setHint(std::string(hint));
}

GUIWindow_GameMenu::GUIWindow_GameMenu() : GameScreenOverlay(WINDOW_GAME_MENU, CHARACTERS_INACTIVE) {
    game_ui_menu_options = assets->getIcon("options");
    view().setBackground(game_ui_menu_options);

    struct Spec {
        Button *button;
        std::string_view id;
        Pointi position;
        UIMessageType message;
        InputAction action;
        LstrId hint;
    };
    // In the order the arrow keys go through them.
    for (const Spec &spec : {Spec{&_newGame, "GameMenu_NewGame", {11, 147}, UIMSG_StartNewGame, INPUT_ACTION_NEW_GAME, LSTR_NEW_GAME},
                             Spec{&_saveGame, "GameMenu_SaveGame", {11, 201}, UIMSG_Game_OpenSaveGameDialog, INPUT_ACTION_SAVE_GAME, LSTR_SAVE_GAME},
                             Spec{&_loadGame, "GameMenu_LoadGame", {11, 255}, UIMSG_Game_OpenLoadGameDialog, INPUT_ACTION_LOAD_GAME, LSTR_LOAD_GAME},
                             Spec{&_controls, "GameMenu_Controls", {233, 147}, UIMSG_Game_OpenOptionsDialog, INPUT_ACTION_OPEN_OPTIONS,
                                  LSTR_SOUND_KEYBOARD_GAME_OPTIONS},
                             Spec{&_quit, "GameMenu_Quit", {233, 201}, UIMSG_Quit, INPUT_ACTION_EXIT_GAME, LSTR_QUIT},
                             Spec{&_resume, "GameMenu_Resume", {233, 255}, UIMSG_GameMenu_ReturnToGame, INPUT_ACTION_BACK_TO_GAME,
                                  LSTR_RETURN_TO_GAME}}) {
        setUpMenuButton(spec.button, spec.id, spec.message, 0, spec.action, localization->str(spec.hint));
        spec.button->setSize({214, 40});
        view().addChild(spec.button, spec.position);
        addWidgetButton(spec.button);
    }

    setKeyboardControlGroup(6, false, 0, 0);
}

GUIWindow_GameMenu::~GUIWindow_GameMenu() = default;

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
    game_ui_options_controls[0] = assets->getIcon("optkb");
    game_ui_options_controls[1] = assets->getIcon("optkb_h");
    game_ui_options_controls[2] = assets->getIcon("resume1");
    game_ui_options_controls[3] = assets->getIcon("optkb_1");
    game_ui_options_controls[4] = assets->getIcon("optkb_2");
    view().setBackground(game_ui_options_controls[0]);

    setUpMenuButton(&_return, "", UIMSG_Escape, 0, INPUT_ACTION_INVALID, "");
    _return.setSize({214, 40});
    view().addChild(&_return, {233, 294});
    setUpMenuButton(&_page1, "", UIMSG_SelectKeyPage1, 0, INPUT_ACTION_INVALID, "");
    _page1.setSize({108, 20});
    view().addChild(&_page1, {11, 294});
    setUpMenuButton(&_page2, "", UIMSG_SelectKeyPage2, 0, INPUT_ACTION_INVALID, "");
    _page2.setSize({108, 20});
    view().addChild(&_page2, {119, 294});
    setUpMenuButton(&_default, "KeyBinding_Default", UIMSG_ResetKeyMapping, 0, INPUT_ACTION_INVALID, "");
    _default.setSize({108, 20});
    view().addChild(&_default, {119, 316});
    setUpMenuButton(&_options, "", UIMSG_Game_OpenOptionsDialog, 0, INPUT_ACTION_INVALID, "");
    _options.setSize({108, 20});
    view().addChild(&_options, {11, 316});
    for (Button *button : {&_return, &_page1, &_page2, &_default, &_options})
        addWidgetButton(button);

    for (int i = 0; i < 2 * ROWS; i++) {
        int column = i / ROWS;
        int row = i % ROWS;
        setUpMenuButton(&_keys[i], "", UIMSG_ChangeKeyButton, i, INPUT_ACTION_INVALID, "");
        _keys[i].setSize({70, 19});
        view().addChild(&_keys[i], {121 + 221 * column, 140 + 19 * row});
        addWidgetButton(&_keys[i]);

        // The names sit on a pitch of their own, a little off the buttons.
        _actionNames[i].setFont(assets->pFontLucida.get());
        view().addChild(&_actionNames[i], {15 + 224 * column, 134 + 21 * row});
        _keyNames[i].setFont(assets->pFontLucida.get());
        view().addChild(&_keyNames[i], {119 + 223 * column, 134 + 21 * row});
    }

    currently_selected_action_for_binding = INPUT_ACTION_INVALID;
    KeyboardPageNum = 1;

    key_map_conflicted.clear();
    curr_key_map = keyboardActionMapping->currentKeybindings(KEYBINDINGS_CONFIGURABLE);
}

GUIWindow_GameKeyBindings::~GUIWindow_GameKeyBindings() = default;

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

    _page1.setImage(KeyboardPageNum == 1 ? game_ui_options_controls[3] : nullptr);
    _page2.setImage(KeyboardPageNum == 1 ? nullptr : game_ui_options_controls[4]);

    int firstAction = KeyboardPageNum == 1 ? 0 : 2 * ROWS;
    for (int i = 0; i < 2 * ROWS; i++) {
        InputAction action = static_cast<InputAction>(firstAction + i);
        _actionNames[i].setText(GetDisplayName(action));
        _actionNames[i].setColor(ui_gamemenu_keys_action_name_color);
        _keyNames[i].setText(GetDisplayName(curr_key_map[action]));
        _keyNames[i].setColor(GameMenuUI_GetKeyBindingColor(action));
    }

    GameScreenOverlay::Update();
}

GUIWindow_GameVideoOptions::GUIWindow_GameVideoOptions() : GameScreenOverlay(WINDOW_VIDEO_OPTIONS, CHARACTERS_INACTIVE) {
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

    setUpMenuButton(&_return, "", UIMSG_Escape, 0, INPUT_ACTION_INVALID, "");
    _return.setSize({214, 40});
    view().addChild(&_return, {233, 294});

    setUpMenuButton(&_gammaLeft, "", UIMSG_ChangeGammaLevel, 4, INPUT_ACTION_INVALID, "");
    _gammaLeft.setSize({17, 17});
    _gammaLeft.setPressedImage(options_menu_skin.uTextureID_ArrowLeft);
    view().addChild(&_gammaLeft, {13, 153});
    setUpMenuButton(&_gamma, "", UIMSG_ChangeGammaLevel, 0, INPUT_ACTION_INVALID, "");
    _gamma.setSize({170, 17});
    _gamma.setStepWidth(17);
    view().addChild(&_gamma, {34, 152});
    setUpMenuButton(&_gammaRight, "", UIMSG_ChangeGammaLevel, 5, INPUT_ACTION_INVALID, "");
    _gammaRight.setSize({17, 17});
    _gammaRight.setPressedImage(options_menu_skin.uTextureID_ArrowRight);
    view().addChild(&_gammaRight, {205, 153});

    // The pictures of the effects that are on sit a unit inside their buttons.
    struct Toggle {
        Button *button;
        Picture *picture;
        UIMessageType message;
        int y;
    };
    for (const Toggle &toggle : {Toggle{&_bloodSplats, &_bloodSplatsOn, UIMSG_ToggleBloodsplats, 272},
                                 Toggle{&_coloredLights, &_coloredLightsOn, UIMSG_ToggleColoredLights, 294},
                                 Toggle{&_tinting, &_tintingOn, UIMSG_ToggleTint, 316}}) {
        setUpMenuButton(toggle.button, "", toggle.message, 0, INPUT_ACTION_INVALID, "");
        toggle.button->setSize({214, 18});
        view().addChild(toggle.button, {11, toggle.y});
        view().addChild(toggle.picture, {12, toggle.y + 1});
    }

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
    int gammaLevel = engine->config->graphics.Gamma.value();
    _gamma.setKnob(game_ui_menu_options_video_gamma_positions[gammaLevel], {0, 2});
    _gamma.setStep(gammaLevel);
    _gammaPreview.setImage(gamma_preview_image);

    _bloodSplatsOn.setImage(engine->config->graphics.BloodSplats.value() ? game_ui_menu_options_video_bloodsplats : nullptr);
    _coloredLightsOn.setImage(engine->config->graphics.ColoredLights.value() ? game_ui_menu_options_video_coloredlights : nullptr);
    _tintingOn.setImage(engine->config->graphics.Tinting.value() ? game_ui_menu_options_video_tinting : nullptr);

    GameScreenOverlay::Update();
}

OptionsMenuSkin options_menu_skin;  // 507C60

GUIWindow_GameOptions::GUIWindow_GameOptions() : GameScreenOverlay(WINDOW_GAME_OPTIONS, CHARACTERS_INACTIVE) {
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
        setUpMenuButton(&_turnSpeeds[i], "", UIMSG_SetTurnSpeed, turnSpeeds[i], INPUT_ACTION_INVALID, "");
        _turnSpeeds[i].setSize(options_menu_skin.uTextureID_TurnSpeed[2 - i]->size());
        view().addChild(&_turnSpeeds[i], {turnSpeedX[i], 262});
    }

    struct Toggle {
        Button *button;
        std::string_view id;
        const std::shared_ptr<GraphicsImage> &image;
        UIMessageType message;
        Pointi position;
    };
    for (const Toggle &toggle : {Toggle{&_walkSound, "GameOptions_WalkSound", options_menu_skin.uTextureID_WalkSound, UIMSG_ToggleWalkSound, {12, 295}},
                                 Toggle{&_showDamage, "GameOptions_ShowDamage", options_menu_skin.uTextureID_ShowDamage, UIMSG_ToggleShowDamage, {120, 295}},
                                 Toggle{&_alwaysRun, "GameOptions_AlwaysRun", options_menu_skin.uTextureID_AlwaysRun, UIMSG_ToggleAlwaysRun, {12, 317}},
                                 Toggle{&_flipOnExit, "GameOptions_FlipOnExit", options_menu_skin.uTextureID_FlipOnExit, UIMSG_ToggleFlipOnExit, {120, 317}}}) {
        setUpMenuButton(toggle.button, toggle.id, toggle.message, 0, INPUT_ACTION_INVALID, "");
        toggle.button->setSize(toggle.image->size());
        view().addChild(toggle.button, toggle.position);
    }

    struct Volume {
        VolumeControl *control;
        std::string_view id;
        UIMessageType message;
        int y;
    };
    for (const Volume &volume : {Volume{&_sound, "GameOptions_SoundVolume", UIMSG_ChangeSoundVolume, 154},
                                 Volume{&_music, "GameOptions_MusicVolume", UIMSG_ChangeMusicVolume, 208},
                                 Volume{&_voice, "GameOptions_VoiceVolume", UIMSG_ChangeVoiceVolume, 262}}) {
        VolumeControl &control = *volume.control;
        setUpMenuButton(&control.left, "", volume.message, 4, INPUT_ACTION_INVALID, "");
        control.left.setSize({16, 16});
        control.left.setPressedImage(options_menu_skin.uTextureID_ArrowLeft);
        view().addChild(&control.left, {235, volume.y});
        setUpMenuButton(&control.right, "", volume.message, 5, INPUT_ACTION_INVALID, "");
        control.right.setSize({16, 16});
        control.right.setPressedImage(options_menu_skin.uTextureID_ArrowRight);
        view().addChild(&control.right, {427, volume.y});
        setUpMenuButton(&control.track, volume.id, volume.message, 0, INPUT_ACTION_INVALID, "");
        control.track.setSize({172, 17});
        control.track.setStepWidth(17);
        view().addChild(&control.track, {255, volume.y});
    }

    setUpMenuButton(&_return, "", UIMSG_Escape, 0, INPUT_ACTION_INVALID, localization->str(LSTR_RETURN_TO_GAME));
    _return.setSize({214, 40});
    view().addChild(&_return, {233, 294});
    setUpMenuButton(&_keyBindings, "", UIMSG_OpenKeyMappingOptions, 0, INPUT_ACTION_PASS, "");
    _keyBindings.setSize({214, 40});
    view().addChild(&_keyBindings, {11, 132});
    setUpMenuButton(&_video, "", UIMSG_OpenVideoOptions, 0, INPUT_ACTION_OPEN_OPTIONS, "");
    _video.setSize({214, 40});
    view().addChild(&_video, {11, 186});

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
    int turnSpeed = engine->config->settings.TurnSpeed.value();
    int selectedTurnSpeed = turnSpeed == 128 ? 0 : turnSpeed == 64 ? 1 : 2;
    for (int i = 0; i < 3; i++)
        _turnSpeeds[i].setImage(i == selectedTurnSpeed ? options_menu_skin.uTextureID_TurnSpeed[2 - i] : nullptr);

    _walkSound.setImage(engine->config->settings.WalkSound.value() ? options_menu_skin.uTextureID_WalkSound : nullptr);
    _showDamage.setImage(engine->config->settings.ShowHits.value() ? options_menu_skin.uTextureID_ShowDamage : nullptr);
    _flipOnExit.setImage(engine->config->settings.FlipOnExit.value() ? options_menu_skin.uTextureID_FlipOnExit : nullptr);
    _alwaysRun.setImage(engine->config->settings.AlwaysRun.value() ? options_menu_skin.uTextureID_AlwaysRun : nullptr);

    for (auto [control, level] : {std::pair{&_sound, engine->config->settings.SoundLevel.value()},
                                  std::pair{&_music, engine->config->settings.MusicLevel.value()},
                                  std::pair{&_voice, engine->config->settings.VoiceLevel.value()}}) {
        control->track.setKnob(options_menu_skin.uTextureID_SoundLevels[level], {2, 0});
        control->track.setStep(level);
    }

    GameScreenOverlay::Update();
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
            current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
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
            current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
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
        current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
        pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_CharacterRecord>(SCREEN_SHOP_INVENTORY);
        return;
    }
}

std::string GameUI_GetMinimapHintText() {
    double v3;            // st7@1
    int v7;               // eax@4
    int global_coord_X;   // [sp+10h] [bp-1Ch]@1
    int global_coord_Y;   // [sp+14h] [bp-18h]@1
    int pY;      // [sp+1Ch] [bp-10h]@1
    int pX;      // [sp+28h] [bp-4h]@1

    std::string result;
    Pointi mousePos = GameUI_MinimapPoint(mouse->position());
    pX = mousePos.x;
    pY = mousePos.y;
    v3 = 1.0 / (float)((signed int)viewparams->uMinimapZoom * 0.000015258789);
    global_coord_X =
        (int64_t)((double)(pX - 557) * v3 + (double)pParty->pos.x);
    global_coord_Y =
        (int64_t)((double)pParty->pos.y - (double)(pY - 74) * v3);
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR ||
        pOutdoor->pBModels.empty()) {
        if (engine->_currentLoadedMapId == MAP_INVALID) {
            result = "No Maze Info for this maze on file!";
        } else {
            result = pMapTable->pInfos[engine->_currentLoadedMapId].name;
        }
    } else {
        for (BSPModel &model : pOutdoor->pBModels) {
            v7 = Vec2i((int)model.boundingCenter.x - global_coord_X,
                       (int)model.boundingCenter.y - global_coord_Y).length();
            if (v7 < 2 * model.boundingRadius) {
                for (int faceId : model.faces) {
                    BLVFace &face = pOutdoor->faces[faceId];
                    if (face.eventId) {
                        if (!(face.attributes & FACE_EVENT_IS_HINT)) {
                            std::string hintString = getEventHintString(face.eventId);
                            if (!hintString.empty())
                                result = hintString;
                        }
                    }
                }
                if (!result.empty())
                    return result;
            }
        }
        if (engine->_currentLoadedMapId == MAP_INVALID) {
            result = "No Maze Info for this maze on file!";
        } else {
            result = pMapTable->pInfos[engine->_currentLoadedMapId].name;
        }
        return result;
    }
    return result;
}

//----- (0041AD6E) --------------------------------------------------------
void GameUI_DrawBookshelf(Pointi panelOrigin) {
    if (bookFlashTimer > pParty->GetPlayingTime())
        bookFlashTimer = {};

    if (pParty->GetPlayingTime() - bookFlashTimer > 128_ticks) {
        bookFlashTimer = pParty->GetPlayingTime();
        bookFlashState = !bookFlashState;
    }

    Pointi offset = panelOrigin - Pointi(468, 0);
    if (bookFlashState && current_screen_type != SCREEN_REST) {
        if (bFlashQuestBook)
            render->DrawQuad2D(game_ui_tome_quests, offset + Pointi(493, 355));
        if (bFlashAutonotesBook)
            render->DrawQuad2D(game_ui_tome_autonotes, offset + Pointi(527, 353));
        if (bFlashHistoryBook)
            render->DrawQuad2D(game_ui_tome_storyline, offset + Pointi(600, 361));
    }

    if (current_screen_type == SCREEN_BOOKS) {
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_QUEST_BOOK)
            render->DrawQuad2D(game_ui_tome_quests, offset + Pointi(493, 355));
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_AUTONOTES_BOOK)
            render->DrawQuad2D(game_ui_tome_autonotes, offset + Pointi(527, 353));
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_JOURNAL_BOOK)
            render->DrawQuad2D(game_ui_tome_storyline, offset + Pointi(600, 361));
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_MAPS_BOOK)
            render->DrawQuad2D(game_ui_tome_maps, offset + Pointi(546, 353));
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_CALENDAR_BOOK)
            render->DrawQuad2D(game_ui_tome_calendar, offset + Pointi(570, 353));
    }
}

static std::string toCompactString(int value) {
    std::string result = value < 1000000 ? fmt::format("{}", value) : fmt::format("{:.4g}M", value * 1e-6);
    assert(result.size() <= 6);
    return result;
}

//----- (0041AEBB) --------------------------------------------------------
void GameUI_DrawFoodAndGold(Pointi panelOrigin) {
    if (uGameState == GAME_STATE_FINAL_WINDOW)
        return;

    int y = _44100D_should_alter_right_panel() ? 381 : 322;
    Recti frame(panelOrigin.x - 468, panelOrigin.y, 640, 480); // The counters are right-justified against the vanilla screen's edge.
    GUIWindow::DrawText(assets->pFontSmallnum.get(), {0, y}, uGameUIFontMain, fmt::format("\r087{}", toCompactString(pParty->GetFood())), frame, 0, uGameUIFontShadow);
    GUIWindow::DrawText(assets->pFontSmallnum.get(), {0, y}, uGameUIFontMain, fmt::format("\r028{}", toCompactString(pParty->GetGold())), frame, 0, uGameUIFontShadow);
    // force to render all queued text now so it wont be delayed and drawn over things it isn't supposed to, like item in hand or nuklear
    render->EndTextNew();
}

//----- (0041B3B6) --------------------------------------------------------
void GameUI_DrawRightPanel() {
    render->DrawQuad2D(game_ui_right_panel_frame, {pViewport.x + pViewport.w - 1, 0});
}

/**
 * Buff icons of the right panel redrawn at 1.5x for the current skin, see `BuffIconRedraw.h`.
 */
struct RedrawnBuffIcons {
    GraphicsImage *panel = nullptr; // The panel these were made from.
    std::unique_ptr<GraphicsImage> erasedPanel; // The panel without its painted outlines, at 1x.
    std::array<std::unique_ptr<GraphicsImage>, 14> atlases; // 126 animation frames of each icon at 1.5x.
    std::array<std::unique_ptr<GraphicsImage>, 14> offImages; // Each icon's outline at 1.5x.
    std::array<Recti, 14> rects; // In pixels from the top left corner of the panel at 1.5x.
};

static Color buffIconLineColor(GraphicsImage *panel) {
    std::string name = ascii::toLower(panel->name());
    if (name.contains("ib-r-b"))
        return Color(95, 178, 215);
    if (name.contains("ib-r-c"))
        return Color(122, 31, 31);
    return Color(82, 60, 15);
}

/**
 * @return                              The redrawn buff icons when the interface is at 1.5x, made on first use for the
 *                                      current skin, or null at any other scale.
 */
static RedrawnBuffIcons *redrawnBuffIcons() {
    static RedrawnBuffIcons result;

    if (render->uiTransform().scale != 1.5f)
        return nullptr;
    if (result.panel == game_ui_rightframe.get())
        return &result;

    std::vector<LodImage> icons;
    std::vector<BuffIconSource> sources;
    for (int i = 0; i < 14; i++) {
        icons.push_back(engine->resources()->rawIcon(fmt::format("isn-{:02}", i + 1)));
        sources.push_back({icons.back().image, pPartySpellbuffsUI_XYs[i] - Pointi(468, 0)});
    }

    RgbaImageView panel = game_ui_rightframe->rgba();
    Color lineColor = buffIconLineColor(game_ui_rightframe.get());
    result.panel = game_ui_rightframe.get();
    result.erasedPanel = GraphicsImage::Create(eraseBuffIconOutlines(panel, sources, lineColor));
    for (int i = 0; i < 14; i++) {
        RedrawnBuffIcon icon = redrawBuffIcon(i, sources[i], panel, lineColor);
        result.rects[i] = icon.rect;
        result.atlases[i] = GraphicsImage::Create(buffIconAtlas(icon, icons[i].palette));
        result.offImages[i] = GraphicsImage::Create(buffIconOffImage(icon, lineColor));
    }
    return &result;
}

GraphicsImage *GameUI_RightPanelImage() {
    if (RedrawnBuffIcons *redrawn = redrawnBuffIcons())
        return redrawn->erasedPanel.get();
    return game_ui_rightframe.get();
}

void GameUI_WritePointedObjectStatusString() {
    // GUIWindow *pWindow;                // edi@7
    // GUIButton *pButton;                // ecx@11
    int requiredSkillpoints;           // ecx@19
    UIMessageType pMessageType1;  // esi@24
    int invmatrixindex;                // eax@41
    // int v16;                           // ecx@46
    Vis_PIDAndDepth pickedObject;        // eax@55
    signed int pickedObjectID = 0;     // ecx@63
    BLVFace *pFace;                    // eax@69
    UIMessageType pMessageType2;  // esi@110
    UIMessageType pMessageType3;  // edx@117
    int pX;                   // [sp+D4h] [bp-Ch]@1
    int pY;                   // [sp+D8h] [bp-8h]@1

    // int testing;

    Pointi mousePos = mouse->position();
    pX = mousePos.x;
    pY = mousePos.y;
    Sizei renDims = render->presentedUiTransform().size;
    if (pX < 0 || pX > renDims.w - 1 || pY < 0 || pY > renDims.h - 1)
        return;

    if (Gui *gui = Gui::active()) {
        auto top = std::ranges::find_if(lWindowList, [](GUIWindow *window) { return !window->isPressedButton(); });
        if (top != lWindowList.end() && (*top)->gui() == gui) {
            if (std::string hint = gui->hint(mousePos); !hint.empty()) {
                engine->_statusBar->setPermanent(hint);
                uLastPointedObjectID = Pid::dummy();
                return;
            }
        }
    }

    auto shouldMirror = [&](GUIWindow *pWindow) -> bool {
        if (pWindow->eWindowType != WINDOW_DIALOGUE)
            return true;
        if (current_screen_type == SCREEN_NPC_DIALOGUE)
            return true;
        if (current_screen_type == SCREEN_HOUSE && currentHouseNpc != -1 && currentHouseNpc < (int)houseNpcs.size())
            return houseNpcs[currentHouseNpc].type == HOUSE_NPC;
        return false;
    };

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
            if (current_character_screen_window ==
                WINDOW_CHARACTER_INVENTORY) {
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
            if (pWindow->Contains(pX, pY)) {
                for (GUIButton *pButton : pWindow->vButtons) {
                    switch (pButton->uButtonType) {
                        case BUTTON_TYPE_NORMAL:  // for dialogue window
                            if (pButton->Contains(pX, pY)) {
                                if (shouldMirror(pWindow))
                                    engine->_statusBar->setPermanent(pButton->label);
                                pMessageType1 = (UIMessageType)pButton->uData;
                                if (pMessageType1)
                                    GameUI_handleHintMessage(pMessageType1, pButton->msg_param);

                                uLastPointedObjectID = Pid::dummy();
                                return;
                            }
                            break;
                        case BUTTON_TYPE_CHARACTER:  // hovering over portraits
                            if (pButton->containsOval(mousePos)) {
                                engine->_statusBar->setPermanent(pButton->label);  // for character name
                                pMessageType2 = (UIMessageType)pButton->uData;
                                if (pMessageType2 != 0)
                                    GameUI_handleHintMessage(pMessageType2, pButton->msg_param);

                                uLastPointedObjectID = Pid::dummy();
                                return;
                            }
                            break;
                        case BUTTON_TYPE_SKILLS:  // hovering over buttons
                            if (pButton->Contains(pX, pY)) {
                                Skill skill = static_cast<Skill>(pButton->msg_param);
                                int skillLevel = pParty->activeCharacter().getSkillValue(skill).level();
                                requiredSkillpoints = skillLevel + 1;

                                if (skills_max_level[skill] <= skillLevel) {
                                    engine->_statusBar->setPermanent(LSTR_YOU_HAVE_ALREADY_MASTERED_THIS_SKILL);
                                } else if (pParty->activeCharacter().uSkillPoints < requiredSkillpoints) {
                                    engine->_statusBar->setPermanent(LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, requiredSkillpoints - pParty->activeCharacter().uSkillPoints);
                                } else {
                                    engine->_statusBar->setPermanent(LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, requiredSkillpoints);
                                }

                                uLastPointedObjectID = Pid::dummy();
                                return;
                            }
                            break;
                    }
                }
            }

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

    // no windows active -outside of game screen area only
    if (!lWindowList.empty()) {
        GUIWindow *win = lWindowList.back();
        if (win->Contains(pX, pY)) {
            // TODO(pskelton): this looks duplicated extract
            for (GUIButton *pButton : win->vButtons) {
                switch (pButton->uButtonType) {
                    case BUTTON_TYPE_NORMAL:
                        if (pButton->Contains(mousePos)) {
                            pMessageType3 = (UIMessageType)pButton->uData;
                            if (pMessageType3 == 0) {  // For books
                                engine->_statusBar->setPermanent(pButton->label);
                            } else {
                                GameUI_handleHintMessage(pMessageType3, pButton->msg_param);
                            }
                            uLastPointedObjectID = Pid::dummy();
                            return;
                        }
                        break;
                    case BUTTON_TYPE_CHARACTER:  // hovering over portraits
                        if (pButton->containsOval(mousePos)) {
                            engine->_statusBar->setPermanent(pButton->label);  // for character name
                            pMessageType2 = (UIMessageType)pButton->uData;
                            if (pMessageType2 != 0)
                                GameUI_handleHintMessage(pMessageType2, pButton->msg_param);
                            uLastPointedObjectID = Pid::dummy();
                            return;
                        }
                        break;
                    case BUTTON_TYPE_SKILLS:
                        // is this one needed?
                        assert(false);  // how does this work?
                             /*                if (pX >= pButton->uX && pX <=
                             pButton->uZ
                             && pY >= pButton->uY && pY <= pButton->uW)
                             {
                             requiredSkillpoints =
                             (pParty->activeCharacter().pActiveSkills[pButton->msg_param]
                             & 0x3F) + 1;

                             std::string str;
                             if (pParty->activeCharacter().uSkillPoints <
                             requiredSkillpoints)      str =
                             localization->formatString(
                             LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, requiredSkillpoints -
                             pParty->activeCharacter().uSkillPoints);
                             else      str =
                             localization->formatString(
                             LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, requiredSkillpoints);
                             engine->_statusBar->setPermanent(str);
                             uLastPointedObjectID = 1;
                             return;
                             }*/
                        break;
                }
            }
        }
    }

    if (uLastPointedObjectID)
        engine->_statusBar->clearPermanent();
    uLastPointedObjectID = Pid();
}

//----- (0044162D) --------------------------------------------------------
void GameUI_DrawPartyBuffIcons(Pointi panelOrigin) {
    if (RedrawnBuffIcons *redrawn = redrawnBuffIcons()) {
        for (int i = 0; i < spellBuffsAtRightPanel.size(); ++i) {
            if (pParty->pPartyBuffs[spellBuffsAtRightPanel[i]].Active()) {
                AtlasLayout layout({16, 8}, redrawn->rects[i].size());
                int frame = (animTimer->time().realtimeMilliseconds() / 20 + 20 * pPartySpellbuffsUI_smthns[i]) % 126;
                render->DrawQuad2DScaled(redrawn->atlases[i], layout[frame], panelOrigin, redrawn->rects[i].topLeft());
            } else {
                Recti all(Pointi(0, 0), redrawn->offImages[i]->size());
                render->DrawQuad2DScaled(redrawn->offImages[i], all, panelOrigin, redrawn->rects[i].topLeft());
            }
        }
        return;
    }

    for (int i = 0; i < spellBuffsAtRightPanel.size(); ++i) {
        if (pParty->pPartyBuffs[spellBuffsAtRightPanel[i]].Active()) {
            std::shared_ptr<GraphicsImage> icon = party_buff_icons[i];
            AtlasLayout layout({16, 8}, {icon->width() / 16, icon->height() / 8});
            int frame = (animTimer->time().realtimeMilliseconds() / 20 + 20 * pPartySpellbuffsUI_smthns[i]) % 126;
            render->DrawQuad2D(icon, layout[frame], panelOrigin + pPartySpellbuffsUI_XYs[i] - Pointi(468, 0));
        }
    }
}

/**
 * @return                              Time of the Fly and Water Walk animations, or nothing on screens that don't
 *                                      show them.
 */
static std::optional<Duration> flyAndWaterWalkFrameTime() {
    if (current_screen_type != SCREEN_GAME && current_screen_type != SCREEN_NPC_DIALOGUE)
        return std::nullopt;
    return animTimer->time() * 50 / 128; // Purposefully slower than what's in the data files.
}

void GameUI_DrawFlyIcon(Pointi position) {
    std::optional<Duration> frameTime = flyAndWaterWalkFrameTime();
    if (!frameTime || !pParty->FlyActive())
        return;

    Duration time = pParty->bFlying ? *frameTime : 0_ticks;
    render->DrawQuad2D(pIconsFrameTable->animationFrame(uIconIdx_FlySpell, time), position);
}

void GameUI_DrawWaterWalkIcon(Pointi position) {
    std::optional<Duration> frameTime = flyAndWaterWalkFrameTime();
    if (!frameTime || !pParty->WaterWalkActive())
        return;

    Duration time = (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) ? *frameTime : 0_ticks;
    render->DrawQuad2D(pIconsFrameTable->animationFrame(uIconIdx_WaterWalk, time), position);
}

void GameUI_DrawCharacterSlot(int index, Pointi origin) {
    Character &character = pParty->pCharacters[index];
    bool invisible = pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active();

    if (character.pCharacterBuffs[CHARACTER_BUFF_BLESS].Active())
        render->DrawQuad2D(game_ui_playerbuff_bless, origin + Pointi(83, 13));
    if (character.pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active())
        render->DrawQuad2D(game_ui_playerbuff_preservation, origin + Pointi(83, 30));
    if (character.pCharacterBuffs[CHARACTER_BUFF_HAMMERHANDS].Active())
        render->DrawQuad2D(game_ui_playerbuff_hammerhands, origin + Pointi(83, 47));
    if (character.pCharacterBuffs[CHARACTER_BUFF_PAIN_REFLECTION].Active())
        render->DrawQuad2D(game_ui_playerbuff_pain_reflection, origin + Pointi(83, 64));

    // An invisible party's faces are grey and a unit to the left.
    Pointi facePosition = origin + Pointi(invisible ? 11 : 12, 8);
    std::shared_ptr<GraphicsImage> face;
    if (character.IsEradicated()) {
        face = game_ui_player_face_eradicated;
        facePosition.y--;
    } else if (character.IsDead()) {
        face = game_ui_player_face_dead;
    } else {
        int faceTextureIndex = 1;
        if (character.portrait == PORTRAIT_TALK) {
            faceTextureIndex = character.talkAnimation.currentFrameIndex();
        } else {
            faceTextureIndex = pPortraitFrameTable->animationFrameIndex(pPortraitFrameTable->animationId(character.portrait),
                                                                        character.portraitTimePassed);
        }
        character.portraitImageIndex = faceTextureIndex - 1;
        face = game_ui_player_faces[index][character.portraitImageIndex];
    }
    if (invisible) {
        render->DrawQuad2D(face, facePosition, colorTable.MediumGrey);
    } else {
        render->DrawQuad2D(face, facePosition);
    }

    bool alert = false;
    if (pParty->bTurnBasedModeOn) {
        if (pTurnEngine->turn_stage != TE_WAIT && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character) {
            for (const TurnBased_QueueElem &element : pTurnEngine->pQueue) {
                if (element.uPackedID.type() != OBJECT_Character)
                    break;
                alert |= element.uPackedID.id() == index;
            }
        }
    } else {
        alert = character.CanAct() && !character.timeToRecovery;
    }
    if (alert) {
        std::shared_ptr<GraphicsImage> alertTexture = game_ui_player_alert_green;
        if (pParty->GetRedAlert()) {
            alertTexture = game_ui_player_alert_red;
        } else if (pParty->GetYellowAlert()) {
            alertTexture = game_ui_player_alert_yellow;
        }
        render->DrawQuad2D(alertTexture, origin + Pointi(7, 4));
    }

    if (character.health > 0) {
        double hpFillRatio = std::min(1.0, static_cast<double>(character.health) / character.GetMaxHealth());
        std::shared_ptr<GraphicsImage> healthBar = game_ui_bar_green;
        if (hpFillRatio <= 0.25) {
            healthBar = game_ui_bar_red;
        } else if (hpFillRatio <= 0.5) {
            healthBar = game_ui_bar_yellow;
        }
        int height = healthBar->height() * hpFillRatio;
        Pointi position = origin + Pointi(0, 22);
        render->SetUIClipRect(Recti(position.x, position.y + healthBar->height() - height, healthBar->width(), height));
        render->DrawQuad2D(healthBar, position);
        render->ResetUIClipRect();
    }
    if (character.mana > 0) {
        double mpFillRatio = std::min(1.0, static_cast<double>(character.mana) / character.GetMaxMana());
        int height = mpFillRatio * game_ui_bar_blue->height();
        Pointi position = origin + Pointi(79, 22);
        render->SetUIClipRect(Recti(position.x, position.y + game_ui_bar_blue->height() - height, game_ui_bar_blue->width(), height));
        render->DrawQuad2D(game_ui_bar_blue, position);
        render->ResetUIClipRect();
    }

    if (pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == index)
        render->DrawQuad2D(game_ui_player_selection_frame, origin + Pointi(2, 0));
}

//----- (00441D38) --------------------------------------------------------
void GameUI_DrawMinimap(const Recti &rect, int zoom) {
    // signed int pW;   // ebx@23
    int LineGreyDim;         // eax@23
    //double startx;      // st7@30
    // signed int ypix;  // eax@37
    // uint16_t *v28; // ecx@37
    // signed int xpix;       // edi@40
    int pPoint_X;         // edi@72
    int pPoint_Y;         // ebx@72
    // unsigned int lPitch;  // [sp+20h] [bp-34h]@1
    // signed int pY;        // [sp+20h] [bp-34h]@23
    // signed int pX;        // [sp+24h] [bp-30h]@23
    signed int xpixoffset16;       // [sp+24h] [bp-30h]@37
    signed int ypixoffset16;    // [sp+28h] [bp-2Ch]@37
    // int map_scale;              // [sp+2Ch] [bp-28h]@30
    // signed int pZ;        // [sp+60h] [bp+Ch]@23
    //double starty;            // [sp+60h] [bp+Ch]@30
    Color pColor;

    Pointi center = rect.center();
    render->SetUIClipRect(rect);

    bool bWizardEyeActive = pParty->wizardEyeActive();
    Mastery uWizardEyeSkillLevel = pParty->wizardEyeSkillLevel();
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_CARTOGRAPHER)) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = uWizardEyeSkillLevel > MASTERY_EXPERT ? uWizardEyeSkillLevel : MASTERY_EXPERT;
    }

    if (engine->config->debug.WizardEye.value()) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = MASTERY_MASTER;
    }

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        // TODO(captainurist): function-local static that owns a texture, make it a member.
        static std::unique_ptr<GraphicsImage> minimaptemp;

        bool partymoved = true;  // TODO(pskelton): actually check for party movement

        if (partymoved) {
            int imageWidth = viewparams->location_minimap->width(); // Assume a square image.

            // Party position in fixpoint image coordinates.
            // Map is 2^16 by 2^16 in in-game coords, but (0, 0) is in the center of the map.
            int partyx16 = static_cast<int>(pParty->pos.x + 32768) * imageWidth;
            int partyy16 = static_cast<int>(32768 - pParty->pos.y) * imageWidth;

            // Top-left corner position in fixpoint image coordinates.
            int startx16 = partyx16 - (rect.w << 16) / (2 * zoom) * imageWidth;
            int starty16 = partyy16 - (rect.h << 16) / (2 * zoom) * imageWidth;

            // TODO(pskelton): could stretch texture rather than rescale
            RgbaImage minimapImage = RgbaImage::solid(Color(), rect.size());
            const RgbaImage &source = viewparams->location_minimap->rgba();
            int step16 = (1 << 16) * imageWidth / zoom;
            for (int dstY = 0, srcY16 = starty16; dstY < rect.h; ++dstY, srcY16 += step16) {
                std::span<Color> dstLine = minimapImage[dstY];
                // A map taller than vanilla's reaches past the edge of the image near the map's edge, where the edge
                // row is repeated.
                std::span<const Color> srcLine = source[std::clamp(srcY16 >> 16, 0, source.height() - 1)];
                for (int dstX = 0, srcX16 = startx16; dstX < rect.w; ++dstX, srcX16 += step16)
                    dstLine[dstX] = srcLine[std::clamp(srcX16 >> 16, 0, source.width() - 1)];
            }

            // draw image
            minimaptemp = GraphicsImage::Create(std::move(minimapImage));
            render->DrawQuad2D(minimaptemp, rect.topLeft());
        } else {
            // no need to update map - just redraw
            render->DrawQuad2D(minimaptemp, rect.topLeft());
        }
        render->BeginLines2D();
    } else if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        render->FillRect(rect, colorTable.NavyBlue);
        uNumBlueFacesInBLVMinimap = 0;
        render->BeginLines2D();
        for (unsigned i = 0; i < (unsigned)pIndoor->mapOutlines.size(); ++i) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[i];

            if (pIndoor->faces[pOutline->uFace1ID].Visible() &&
                pIndoor->faces[pOutline->uFace2ID].Visible()) {
                if (pOutline->uFlags & 1 || pIndoor->faces[pOutline->uFace1ID].attributes & FACE_SeenByParty ||
                    pIndoor->faces[pOutline->uFace2ID].attributes & FACE_SeenByParty) {
                    pOutline->uFlags = pOutline->uFlags | 1;
                    pIndoor->_visible_outlines[i >> 3] |= 1 << (7 - i % 8);

                    // Outdoor map size is 65536 x 65536, so we're normalizing the coords the same way it's done for
                    // outdoor maps.
                    Vec2f Vert1 = (pIndoor->vertices[pIndoor->mapOutlines[i].uVertex1ID] - pParty->pos).xy() / 65536.0f;
                    Vec2f Vert2 = (pIndoor->vertices[pIndoor->mapOutlines[i].uVertex2ID] - pParty->pos).xy() / 65536.0f;

                    // In-game VS screen-space Y are flipped.
                    Vert1.y = -Vert1.y;
                    Vert2.y = -Vert2.y;

                    Vec2i linea = center + (zoom * Vert1).toInt();
                    Vec2i lineb = center + (zoom * Vert2).toInt();

                    if (bWizardEyeActive && uWizardEyeSkillLevel >= MASTERY_MASTER &&
                        (pIndoor->faces[pOutline->uFace1ID].Clickable() ||
                            pIndoor->faces[pOutline->uFace2ID].Clickable()) &&
                        (pIndoor->faces[pOutline->uFace1ID].eventId ||
                            pIndoor->faces[pOutline->uFace2ID].eventId)) {
                        if (uNumBlueFacesInBLVMinimap < 49) {
                            pBlueFacesInBLVMinimapIDs[uNumBlueFacesInBLVMinimap++] = i;
                            continue;
                        }
                    }

                    LineGreyDim = std::abs(pOutline->sZ - pParty->pos.z) / 8;
                    if (LineGreyDim > 100) LineGreyDim = 100;
                    render->RasterLine2D(linea, lineb, viewparams->pPalette[-LineGreyDim + 200]);
                }
            }
        }

        for (unsigned i = 0; i < uNumBlueFacesInBLVMinimap; ++i) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[pBlueFacesInBLVMinimapIDs[i]];
            int pX = center.x + zoom * (pIndoor->vertices[pOutline->uVertex1ID].x - pParty->pos.x) / 65536.0f;
            int pY = center.y - zoom * (pIndoor->vertices[pOutline->uVertex1ID].y - pParty->pos.y) / 65536.0f;
            int pZ = center.x + zoom * (pIndoor->vertices[pOutline->uVertex2ID].x - pParty->pos.x) / 65536.0f;
            int pW = center.y - zoom * (pIndoor->vertices[pOutline->uVertex2ID].y - pParty->pos.y) / 65536.0f;
            render->RasterLine2D(Pointi(pX, pY), Pointi(pZ, pW), ui_game_minimap_outline_color);
        }
    }

    // opengl needs slightly modified lines to show up properly
    int lineadj = 1;

    // draw objects on the minimap
    if (bWizardEyeActive) {
        if (uWizardEyeSkillLevel >= MASTERY_EXPERT) {
            for (unsigned i = 0; i < pSpriteObjects.size(); ++i) {
                if (pSpriteObjects[i].spriteId == SPRITE_NULL || !pSpriteObjects[i].uObjectDescID)
                    continue;
                // if (uWizardEyeSkillLevel == 1
                pPoint_X = center.x + (pSpriteObjects[i].vPosition.x - pParty->pos.x) * zoom / 65536.0f;
                pPoint_Y = center.y - (pSpriteObjects[i].vPosition.y - pParty->pos.y) * zoom / 65536.0f;
                // if ( pPoint_X >= render->raster_clip_x && pPoint_X <=
                // render->raster_clip_z &&
                //     pPoint_Y >= render->raster_clip_y && pPoint_Y <=
                //     render->raster_clip_w)
                {
                    if (pObjectTable->pObjects[pSpriteObjects[i].uObjectDescID]
                            .uFlags &
                        OBJECT_DESC_UNPICKABLE) {
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y), Pointi(pPoint_X + 1, pPoint_Y + 1),
                                             ui_game_minimap_projectile_color);
                    } else if (zoom > 512) {
                        render->RasterLine2D(Pointi(pPoint_X - 2, pPoint_Y), Pointi(pPoint_X - 2, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 2), Pointi(pPoint_X, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X + 1, pPoint_Y - 1), Pointi(pPoint_X + 1, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X + 2, pPoint_Y), Pointi(pPoint_X + 2, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                    } else {
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 1), Pointi(pPoint_X, pPoint_Y + lineadj),
                                             ui_game_minimap_treasure_color);
                    }
                }
            }
        }
        for (const Actor &actor : pActors) {
            if (actor.aiState != Removed &&
                actor.aiState != Disabled &&
                (actor.aiState == Dead || actor.ActorNearby())) {
                pPoint_X = center.x + (actor.pos.x - pParty->pos.x) * zoom / 65536.0f;
                pPoint_Y = center.y - (actor.pos.y - pParty->pos.y) * zoom / 65536.0f;
                // if ( pPoint_X >= render->raster_clip_x && pPoint_X <=
                // render->raster_clip_z
                //  && pPoint_Y >= render->raster_clip_y && pPoint_Y <=
                //  render->raster_clip_w )
                {
                    pColor = ui_game_minimap_actor_friendly_color;
                    if (actor.attributes & ACTOR_HOSTILE)
                        pColor = ui_game_minimap_actor_hostile_color;
                    if (actor.aiState == Dead)
                        pColor = ui_game_minimap_actor_corpse_color;
                    if (zoom > 1024) {
                        render->RasterLine2D(Pointi(pPoint_X - 2, pPoint_Y - 1), Pointi(pPoint_X - 2, pPoint_Y + 1 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 2), Pointi(pPoint_X - 1, pPoint_Y + 2 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 2), Pointi(pPoint_X, pPoint_Y + 2 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X + 1, pPoint_Y - 2), Pointi(pPoint_X + 1, pPoint_Y + 2 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X + 2, pPoint_Y - 1), Pointi(pPoint_X + 2, pPoint_Y + 1 + lineadj),
                                             pColor);
                    } else {
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 1), Pointi(pPoint_X, pPoint_Y + lineadj),
                                             pColor);
                    }
                }
            }
        }
        for (unsigned i = 0; i < (signed int)pLevelDecorations.size(); ++i) {
            if (pLevelDecorations[i].uFlags & LEVEL_DECORATION_VISIBLE_ON_MAP) {
                pPoint_X = center.x + (pLevelDecorations[i].vPosition.x - pParty->pos.x) * zoom / 65536.0f;
                pPoint_Y = center.y - (pLevelDecorations[i].vPosition.y - pParty->pos.y) * zoom / 65536.0f;

                // if ( pPoint_X >= render->raster_clip_x && pPoint_X <=
                // render->raster_clip_z
                //  && pPoint_Y >= render->raster_clip_y && pPoint_Y <=
                //  render->raster_clip_w )
                {
                    if ((signed int)zoom > 512) {
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + 1), ui_game_minimap_decoration_color_1);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 1), Pointi(pPoint_X, pPoint_Y + 1), ui_game_minimap_decoration_color_1);
                        render->RasterLine2D(Pointi(pPoint_X + 1, pPoint_Y - 1), Pointi(pPoint_X + 1, pPoint_Y + 1), ui_game_minimap_decoration_color_1);
                    } else {
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y), Pointi(pPoint_X, pPoint_Y), ui_game_minimap_decoration_color_1);
                    }
                }
            }
        }
    }

    render->EndLines2D();

    // draw arrow on the minimap(include. Ritor1)
    unsigned arrow_idx;
    int rotate = pParty->_viewYaw & TrigLUT.uDoublePiMask;
    if (rotate <= 1920) arrow_idx = 6;
    if (rotate < 1664) arrow_idx = 5;
    if (rotate <= 1408) arrow_idx = 4;
    if (rotate < 1152) arrow_idx = 3;
    if (rotate <= 896) arrow_idx = 2;
    if (rotate < 640) arrow_idx = 1;
    if (rotate <= 384) arrow_idx = 0;
    if (rotate < 128 || rotate > 1920) arrow_idx = 7;
    render->DrawQuad2D(game_ui_minimap_dirs[arrow_idx], {center.x - 3, center.y - 3});
    render->ResetUIClipRect();
}

void GameUI_DrawMinimapCompass(Pointi panelOrigin) {
    Pointi window = panelOrigin + Pointi(73, 136); // The opening of the compass in the panel.
    render->SetUIClipRect(Recti(window, Sizei(26, game_ui_minimap_compass->height())));
    render->DrawQuad2D(game_ui_minimap_compass, {window.x + static_cast<int>(floorf((pParty->_viewYaw * 0.1171875) + 0.5f)) - 256, window.y});
    render->ResetUIClipRect();
}

//----- (00441498) --------------------------------------------------------
void GameUI_DrawTorchlightAndWizardEye(Pointi panelOrigin) {
    if (current_screen_type == SCREEN_GAME ||
        current_screen_type == SCREEN_MENU ||
        current_screen_type == SCREEN_OPTIONS ||
        current_screen_type == SCREEN_REST ||
        current_screen_type == SCREEN_SPELL_BOOK ||
        current_screen_type == SCREEN_CHEST ||
        current_screen_type == SCREEN_SAVEGAME ||
        current_screen_type == SCREEN_LOADGAME ||
        current_screen_type == SCREEN_CHEST_INVENTORY ||
        current_screen_type == SCREEN_BOOKS ||
        current_screen_type == SCREEN_BRANCHLESS_NPC_DIALOG ||
        current_screen_type == SCREEN_QUICK_REFERENCE) {
        if (pParty->TorchlightActive())
            render->DrawQuad2D(pIconsFrameTable->animationFrame(game_ui_torchLight, animTimer->time()), panelOrigin);
        if (pParty->wizardEyeActive())
            render->DrawQuad2D(pIconsFrameTable->animationFrame(game_ui_wizardEye, animTimer->time()), panelOrigin + Pointi(138, 0));
    }
}

//----- (00491F87) --------------------------------------------------------
void GameUI_DrawHireling(int slot, Pointi position) {
    if (isHirelingsBlockedOnMap(engine->_currentLoadedMapId))
        return;

    FlatHirelings buf;
    buf.Prepare();
    int i = pParty->hirelingScrollPosition + slot;
    if (i >= buf.Size())
        return;

    render->DrawQuad2D(assets->getIcon(fmt::format("NPC{:03}", buf.Get(i)->portraitId)), position);

    // Dark sacrifice animation.
    if (!buf.IsFollower(i) && buf.GetSacrificeStatus(i)->inProgress) {
        render->DrawQuad2D(
            pIconsFrameTable->animationFrame(pIconsFrameTable->animationId("spell96"), buf.GetSacrificeStatus(i)->elapsedTime),
            position);
    }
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

std::string GameUI_DateTimeText() {
    CivilTime time = pParty->GetPlayingTime().toCivilTime();
    return fmt::format(
        "{}:{:02}{} {} {} {} {}",
        time.hourAmPm,
        time.minute,
        localization->amPm(time.isPm),
        localization->dayName(time.dayOfWeek - 1),
        time.day,
        localization->monthName(time.month - 1),
        time.year);
}

std::string GameUI_HealthManaText(int characterIndex) {
    Character *character = &pParty->pCharacters[characterIndex];
    return fmt::format("{} / {} {}    {} / {} {}",
        character->GetHealth(), character->GetMaxHealth(), localization->str(LSTR_HIT_POINTS),
        character->GetMana(), character->GetMaxMana(), localization->str(LSTR_SPELL_POINTS));
}

std::string GameUI_CharacterStatusText(int characterIndex) {
    Character *character = &pParty->pCharacters[characterIndex];
    return fmt::format("{}: {}", NameAndTitle(character->name, character->classType),
        localization->characterConditionName(character->GetMajorConditionIdx()));
}

std::string GameUI_FoodText() {
    return localization->format(LSTR_YOU_HAVE_LU_FOOD, pParty->GetFood());
}

std::string GameUI_FundsText() {
    return localization->format(LSTR_YOU_HAVE_D_TOTAL_GOLD_D_IN_THE_BANK, pParty->GetGold() + pParty->uNumGoldInBank, pParty->uNumGoldInBank);
}

void GameUI_handleHintMessage(UIMessageType type, int param) {
    switch (type) {
        case UIMSG_HintSelectRemoveQuickSpellBtn: {
            if (spellbookSelectedSpell != SPELL_NONE && spellbookSelectedSpell != pParty->activeCharacter().uQuickSpell) {
                engine->_statusBar->setPermanent(LSTR_SET_S_AS_THE_READY_SPELL, pSpellStats->pInfos[spellbookSelectedSpell].name);
            } else if (pParty->activeCharacter().uQuickSpell != SPELL_NONE) {
                engine->_statusBar->setPermanent(LSTR_CLICK_HERE_TO_REMOVE_YOUR_QUICK_SPELL);
            } else {
                engine->_statusBar->setPermanent(LSTR_SELECT_A_SPELL_THEN_CLICK_HERE_TO_SET_A);
            }
            break;
        }

        case UIMSG_Spellbook_ShowHightlightedSpellInfo: {
            if (!pParty->hasActiveCharacter())
                break;
            SpellId selectedSpell = static_cast<SpellId>(param);
            if (isHoldingMouseRightButton())
                dword_507B00_spell_info_to_draw_in_popup = selectedSpell;
            if (spellbookSelectedSpell == selectedSpell) {
                engine->_statusBar->setPermanent(LSTR_CAST_S, pSpellStats->pInfos[selectedSpell].name);
            } else {
                engine->_statusBar->setPermanent(LSTR_SELECT_S, pSpellStats->pInfos[selectedSpell].name);
            }
            break;
        }

        case UIMSG_ShowStatus_DateTime:
            engine->_statusBar->setPermanent(GameUI_DateTimeText());
            break;

        case UIMSG_ShowStatus_ManaHP:
            engine->_statusBar->setPermanent(GameUI_HealthManaText(param - 1));
            break;

        case UIMSG_ShowStatus_Player:
            engine->_statusBar->setPermanent(GameUI_CharacterStatusText(param));
            break;

        case UIMSG_ShowStatus_Food:
            engine->_statusBar->setPermanent(GameUI_FoodText());
            break;

        case UIMSG_ShowStatus_Funds:
            engine->_statusBar->setPermanent(GameUI_FundsText());
            break;

        case UIMSG_HintBeaconSlot: {
            if (pGUIWindow_CurrentMenu)
                (dynamic_cast<GUIWindow_LloydsBook*>(pGUIWindow_CurrentMenu.get()))->hintBeaconSlot(param);
            break;
        }

        case UIMSG_HintTownPortal: {
            if (pGUIWindow_CurrentMenu)
                (dynamic_cast<GUIWindow_TownPortalBook*>(pGUIWindow_CurrentMenu.get()))->hintTown(param);
            break;
        }

        case UIMSG_7A: {
            // unknown
            // button msg UIMSG_InventoryLeftClick
            break;
        }

        default: {
            MM_WARNING("GameUI_handleHintMessage - Unhandled message type: {}", static_cast<int>(type));
            break;
        }
    }
}
