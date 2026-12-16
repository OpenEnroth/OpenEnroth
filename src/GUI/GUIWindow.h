#pragma once

#include <array>
#include <cstdint>
#include <list>
#include <memory>
#include <span>
#include <vector>
#include <string>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Localization.h"
#include "Engine/PartyEnums.h"
#include "Engine/Objects/NPCEnums.h"
#include "Engine/Objects/ItemEnums.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIDialogues.h"

#include "Io/InputEnums.h"
#include "Io/KeyboardInputHandler.h"

#include "Core/Time/Time.h"

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Size.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"

#include "Utility/IndexedArray.h"

namespace Io {
class Mouse;
} // namespace Io

class GUIFont;
class GUIButton;
class Gui;
class Button;
class GUIWindow_House;
class GUIWindow_Chest;
class GUIWindow_MessageScroll;
class GUIWindow_BranchlessDialogue;
class GUIWindow_GameOver;
class Character;
struct NPCData;
class GraphicsImage;
class TargetedSpellUI;
struct Item;

// TODO(pskelton): move to button
enum class ButtonType {
    BUTTON_TYPE_NORMAL = 0,
    BUTTON_TYPE_CHARACTER,
};
using enum ButtonType;

class GUIWindow {
 public:
    GUIWindow(WindowType windowType, Pointi position, Sizei dimensions, std::string_view hint = {});
    virtual ~GUIWindow();

    // no copying
    GUIWindow(const GUIWindow& other) = delete;
    GUIWindow& operator=(const GUIWindow& other) = delete;

    GUIButton *CreateButton(Pointi position, Sizei dimensions, ButtonType uButtonType, int uData,
                            UIMessageType msg, unsigned int msg_param, InputAction action = INPUT_ACTION_INVALID, std::string_view label = {},
                            std::vector<std::shared_ptr<GraphicsImage>> textures = {});

    GUIButton *CreateButton(std::string id, Pointi position, Sizei dimensions, ButtonType uButtonType, int uData,
                            UIMessageType msg, unsigned int msg_param, InputAction action = INPUT_ACTION_INVALID, std::string_view label = {},
                            std::vector<std::shared_ptr<GraphicsImage>> textures = {});

    void CreateCharacterButtons();

    /**
     * @return                          Widget tree of this window, or null for a window that only has the vanilla
     *                                  layout.
     */
    virtual Gui *gui() {
        return nullptr;
    }

    /**
     * @return                          Whether this window only shows a pressed button for a moment, over whatever
     *                                  screen is under it.
     */
    [[nodiscard]] virtual bool isPressedButton() const {
        return false;
    }

    /**
     * @param button                    Widget button of this window. Its hotkey works while the window is open, and
     *                                  tests find it by id. It has to live as long as the window.
     */
    void addWidgetButton(Button *button);

    [[nodiscard]] std::span<Button *const> widgetButtons() const {
        return _widgetButtons;
    }

    /**
     * Forgets the window's widget buttons, for a window that makes new ones.
     */
    void removeWidgetButtons() {
        _widgetButtons.clear();
    }

    bool Contains(unsigned int x, unsigned int y);

    int DrawTextInRect(GUIFont *font, Pointi position, Color color, std::string_view text, int rect_width, int reverse_text);

    static void InitializeGUI();
    static void DrawText(GUIFont *font, Pointi position, Color color, std::string_view text, Recti frameRect, int maxY = 0, Color shadowColor = colorTable.Black);
    static void DrawTitleText(GUIFont *font, int horizontalMargin, int verticalMargin, Color color, std::string_view text, int lineSpacing, Recti frameRect);
    static void DrawFlashingInputCursor(int uX, int uY, GUIFont *a2, Recti frameRect);
    // TODO(pskelton): string_view or ref?
    static void DrawMessageBox(Recti& frameRect, std::string hint);

    /**
     * Draws the dialogue panel with background, e.g. for showing Arcomage rules in a tavern. Automatically switches
     * to smaller font if text is too tall.
     *
     * @param text                  Text to display in the panel. If empty, nothing is drawn.
     */

    GUIButton *GetControl(unsigned int uID);

    /**
     * Posts the message of a control of the keyboard group, see `setKeyboardControlGroup()`. The controls are the
     * window's widget buttons when it has any, its `vButtons` otherwise.
     *
     * @param index                     Index of the control.
     */
    void postControlMessage(int index);

    /**
     * @param index                     Index of a control of the keyboard group.
     * @param point                     Mouse position.
     * @return                          Whether the control takes the mouse at the point.
     */
    [[nodiscard]] bool controlContains(int index, Pointi point);

    /**
     * @offset 0x41D08F
     */
    void setKeyboardControlGroup(int buttonsCount, bool msgOnSelect, int selectStep, int initialPosition);

    virtual void Update() {}
    void DeleteButtons();


    Recti frameRect;
    WindowType eWindowType = WINDOW_NULL;
    int field_24 = 0;
    int pNumPresenceButton = 0;
    int pCurrentPosActiveItem = 0;
    bool _msgOnKeyboardSelect = true;
    int _selectStep = 0;
    int pStartingPosActiveItem = 0;
    WindowInputStatus keyboard_input_status = WINDOW_INPUT_NONE;
    bool receives_keyboard_input = false;
    std::string sHint;
    std::vector<GUIButton*> vButtons;

    std::shared_ptr<Io::Mouse> mouse = nullptr;

 private:
    std::vector<Button *> _widgetButtons;
};

class OnButtonClick : public GUIWindow {
 public:
    OnButtonClick(Pointi position, Sizei dimensions, GUIButton *button, std::string_view hint = {}, bool playSound = true) :
        GUIWindow(WINDOW_PRESSED_BUTTON, position, dimensions, hint),
        _playSound(playSound),
        _button(button)
    {}

    virtual void Update() override;

    [[nodiscard]] virtual bool isPressedButton() const override {
        return true;
    }

 private:
    bool _playSound = false;
    GUIButton *_button = nullptr;
};

class OnButtonClick3 : public GUIWindow {
 public:
    OnButtonClick3(WindowType windowType, Pointi position, Sizei dimensions, GUIButton *button, std::string_view hint = {});

    virtual void Update() override;

    [[nodiscard]] virtual bool isPressedButton() const override {
        return true;
    }

 private:
    GUIButton *_button = nullptr;
    Pointi _offset; // Of the pressed image from the button.
};

class OnSaveLoad : public GUIWindow {
 public:
    OnSaveLoad(Pointi position, Sizei dimensions, GUIButton *button, std::string_view hint = {}) :
        GUIWindow(WINDOW_SAVE_LOAD_BUTTON, position, dimensions, hint),
        _button(button)
    {}

    virtual void Update() override;

    [[nodiscard]] virtual bool isPressedButton() const override {
        return true;
    }

 private:
    GUIButton *_button = nullptr;
};

class OnCancel : public GUIWindow {
 public:
    OnCancel(Pointi position, Sizei dimensions, GUIButton *button, std::string_view hint = {}) :
        GUIWindow(WINDOW_GENERIC_CANCEL, position, dimensions, hint),
        _button(button)
    {}

    virtual void Update() override;

    [[nodiscard]] virtual bool isPressedButton() const override {
        return true;
    }

 private:
    GUIButton *_button = nullptr;
};

class OnCancel2 : public GUIWindow {
 public:
    OnCancel2(Pointi position, Sizei dimensions, GUIButton *button, std::string_view hint = {}) :
        GUIWindow(WINDOW_EXIT_CHARACTER_WINDOW, position, dimensions, hint),
        _button(button)
    {}

    virtual void Update() override;

    [[nodiscard]] virtual bool isPressedButton() const override {
        return true;
    }

 private:
    GUIButton *_button = nullptr;
};

class OnCancel3 : public GUIWindow {
 public:
    OnCancel3(Pointi position, Sizei dimensions, GUIButton *button, std::string_view hint = {}) :
        GUIWindow(WINDOW_LOAD_GAME_CANCEL_BUTTON, position, dimensions, hint),
        _button(button)
    {}

    virtual void Update() override;

    [[nodiscard]] virtual bool isPressedButton() const override {
        return true;
    }

 private:
    GUIButton *_button = nullptr;
};

extern WindowType current_character_screen_window;
extern std::list<GUIWindow*> lWindowList;

class WindowManager {
 public:
    WindowManager() {}
    virtual ~WindowManager() {}

    void DeleteAllVisibleWindows();
};

extern WindowManager windowManager;

/**
 * @param offset                        Of the leather from its vanilla place.
 */
void draw_leather(Pointi offset);

// main menu ui
void MainMenuUI_LoadFontsAndSomeStuff();
void UI_Create();

// game ui
void GameUI_DrawRightPanel();

/**
 * Draws the flashing tomes of the bookshelf, and the tome of the open book.
 *
 * @param panelOrigin                   Where the top left corner of the vanilla right panel is, at (468, 0) in the
 *                                      vanilla layout.
 */
void GameUI_DrawBookshelf(Pointi panelOrigin);

/**
 * Draws the food and gold counters, lower where the right panel art of houses and dialogues covers the column.
 *
 * @param panelOrigin                   Where the top left corner of the vanilla right panel is.
 */
void GameUI_DrawFoodAndGold(Pointi panelOrigin);

/**
 * @param value                         Food or gold.
 * @return                              The value in at most six characters, like the counters of the right column show
 *                                      it.
 */
[[nodiscard]] std::string toCompactString(int value);

/**
 * Draws a character's place on the band: the buff icons, the portrait, the alert, the health and mana bars and the
 * selection frame.
 *
 * @param index                         Index of the character.
 * @param origin                        Top left corner of the place. In the vanilla layout it's 11 units left of the
 *                                      portrait and at y 380.
 */
void GameUI_DrawCharacterSlot(int index, Pointi origin);

/**
 * @param slot                          0 or 1, counted from the hireling scroll position.
 * @param position                      Top left corner of the portrait.
 */
void GameUI_DrawHireling(int slot, Pointi position);

/**
 * Draws the map, its lines and the party's arrow. The compass and the frame are drawn separately.
 *
 * @param rect                          Screen rect to draw the minimap at, 137x117 in the vanilla layout.
 * @param zoom                          The number of screen pixels a location map should take. Default outdoor zoom
 *                                      level is 512, so that means that an outdoor location map would take 512x512
 *                                      pixels on screen if not cropped. For indoor locations, this is the number of
 *                                      screen pixels an indoor location the size of a regular outdoor location would
 *                                      take. Note that outdoor location size is 2^16x2^16 in in-game coordinates.
 */
void GameUI_DrawMinimap(const Recti &rect, int zoom);

/**
 * @param panelOrigin                   Where the top left corner of the vanilla right panel is.
 */
void GameUI_DrawMinimapCompass(Pointi panelOrigin);

std::string GameUI_GetMinimapHintText();

/**
 * @param panelOrigin                   Where the top left corner of the vanilla right panel is.
 */
void GameUI_DrawPartyBuffIcons(Pointi panelOrigin);

void GameUI_DrawFlyIcon(Pointi position);
void GameUI_DrawWaterWalkIcon(Pointi position);

/**
 * @param panelOrigin                   Where the top left corner of the vanilla right panel is. Torchlight is drawn
 *                                      there and wizard eye 138 units to the right.
 */
void GameUI_DrawTorchlightAndWizardEye(Pointi panelOrigin);

[[nodiscard]] std::string GameUI_DateTimeText();
[[nodiscard]] std::string GameUI_HealthManaText(int characterIndex);
[[nodiscard]] std::string GameUI_CharacterStatusText(int characterIndex);
[[nodiscard]] std::string GameUI_FoodText();
[[nodiscard]] std::string GameUI_FundsText();

/**
 * @param time                          Time span.
 * @return                              The span in days and hours, with minutes when it's under a day and seconds
 *                                      when it's under an hour, like "2 Days 3 Hours".
 */
[[nodiscard]] std::string MakeDateTimeString(Duration time);

// character ui
/**
 * @param player                        Character whose inventory it is.
 * @param coverStrip                    Whether the strip of the inventory that's under the four buttons is covered.
 * @param offset                        Of the inventory from its vanilla place.
 */
void CharacterUI_InventoryTab_Draw(Character *player, bool coverStrip, Pointi offset);
/**
 * Draws the paperdoll and fills `equipmentHitMap` in vanilla coordinates.
 *
 * @param player                        Character whose paperdoll it is.
 * @param offset                        Of the paperdoll from its vanilla place.
 */
void CharacterUI_DrawPaperdoll(Character *player, Pointi offset);
/**
 * @param player                        Character whose paperdoll it is.
 * @param offset                        Of the paperdoll from its vanilla place.
 */
void CharacterUI_DrawPaperdollWithRingOverlay(Character *player, Pointi offset);
/**
 * @param gridOffset                    Top left corner of the grid in vanilla coordinates.
 * @param offset                        Of the grid from its vanilla place.
 */
void CharacterUI_DrawPickedItemUnderlay(Vec2i gridOffset, Pointi offset);

/**
 * @offset 0x417AD4
 */
Color GetSkillColor(Class uPlayerClass, Skill uPlayerSkillType, Mastery skill_mastery);

void GUI_UpdateWindows();
Color GetConditionDrawColor(Condition uConditionIdx);
Color UI_GetHealthManaAndOtherQualitiesStringColor(int current_pos, int base_pos);
int GetSizeInInventorySlots(int uNumPixels);
/**
 * Presses the button of the topmost window whose hotkey the key is.
 *
 * @param hotkey                        Key that was pressed.
 * @return                              Whether a button was pressed.
 */
bool GUI_HandleHotkey(PlatformKey hotkey);
void GUI_ReplaceHotkey(PlatformKey oldKey, PlatformKey newKey, char bFirstCall);
void DrawBuff_remaining_time_string(int uY, Recti window,
                                    Duration remaining_time, GUIFont *Font);
void SetUserInterface(PartyAlignment alignment);
void CreateMsgScrollWindow(ItemId mscroll_id);
void CreateScrollWindow();
void OnPaperdollLeftClick();
void DialogueEnding();

/**
 * @offset 0x4637E0
 */
bool isHoldingMouseRightButton();

/**
 * @offset 0x495461
 */
std::string BuildDialogueString(std::string_view str, int uPlayerID, NPCData *npc,
                                Item *item = nullptr, HouseId houseId = HOUSE_INVALID, ShopScreen shop_screen = SHOP_SCREEN_INVALID,
                                Time *a6 = nullptr);


extern std::unique_ptr<GUIWindow> pPrimaryWindow;
extern std::unique_ptr<GUIWindow> pGUIWindow_CurrentMenu;
extern std::unique_ptr<GUIWindow_Chest> pGUIWindow_CurrentChest;
extern std::unique_ptr<GUIWindow_House> window_SpeakInHouse;
extern std::unique_ptr<GUIWindow> pDialogueWindow;
extern std::unique_ptr<GUIWindow_MessageScroll> pGUIWindow_ScrollWindow;
extern std::unique_ptr<TargetedSpellUI> pGUIWindow_CastTargetedSpell;
extern std::unique_ptr<GUIWindow_GameOver> pGameOverWindow;
extern std::unique_ptr<GUIWindow_BranchlessDialogue> pGUIWindow_BranchlessDialogue;

extern Color ui_mainmenu_copyright_color;
extern Color ui_character_tooltip_header_default_color;
extern Color ui_character_default_text_color;
extern Color ui_character_skill_highlight_color;
extern Color ui_character_header_text_color;
extern Color ui_character_bonus_text_color;
extern Color ui_character_bonus_text_color_neg;
extern Color ui_character_skill_upgradeable_color;
extern Color ui_character_skill_default_color;
extern Color ui_character_stat_default_color;
extern Color ui_character_stat_buffed_color;
extern Color ui_character_stat_debuffed_color;
extern Color ui_character_skillinfo_can_learn;
extern Color ui_character_skillinfo_can_learn_gm;
extern Color ui_character_skillinfo_cant_learn;
extern Color ui_character_condition_normal_color;
extern Color ui_character_condition_light_color;
extern Color ui_character_condition_moderate_color;
extern Color ui_character_condition_severe_color;
extern std::array<Color, 6> ui_character_award_color;
extern Color ui_game_minimap_outline_color;
extern Color ui_game_minimap_actor_friendly_color;
extern Color ui_game_minimap_actor_hostile_color;
extern Color ui_game_minimap_actor_corpse_color;
extern Color ui_game_minimap_decoration_color_1;
extern Color ui_game_minimap_projectile_color;
extern Color ui_game_minimap_treasure_color;
extern Color ui_gamemenu_video_gamma_title_color;
extern Color ui_gamemenu_keys_action_name_color;
extern Color ui_gamemenu_keys_key_selection_blink_color_1;
extern Color ui_gamemenu_keys_key_selection_blink_color_2;
extern Color ui_gamemenu_keys_key_default_color;
extern Color ui_book_quests_title_color;
extern Color ui_book_quests_text_color;
extern Color ui_book_autonotes_title_color;
extern Color ui_book_autonotes_text_color;
extern Color ui_book_map_title_color;
extern Color ui_book_map_coordinates_color;
extern Color ui_book_calendar_title_color;
extern Color ui_book_calendar_time_color;
extern Color ui_book_calendar_day_color;
extern Color ui_book_calendar_month_color;
extern Color ui_book_calendar_year_color;
extern Color ui_book_calendar_moon_color;
extern Color ui_book_calendar_location_color;
extern Color ui_book_journal_title_color;
extern Color ui_book_journal_text_color;
extern Color ui_book_journal_text_shadow;
extern Color ui_game_dialogue_npc_name_color;
extern Color ui_game_dialogue_option_highlight_color;
extern Color ui_game_dialogue_option_normal_color;
extern Color ui_house_player_cant_interact_color;

class GraphicsImage;
extern std::shared_ptr<GraphicsImage> ui_exit_cancel_button_background;
extern std::shared_ptr<GraphicsImage> game_ui_right_panel_frame;
extern std::shared_ptr<GraphicsImage> dialogue_ui_x_ok_u;
extern std::shared_ptr<GraphicsImage> dialogue_ui_x_x_u;

extern std::shared_ptr<GraphicsImage> ui_buttdesc2;
extern std::shared_ptr<GraphicsImage> ui_buttyes2;

extern std::shared_ptr<GraphicsImage> ui_btn_npc_right;
extern std::shared_ptr<GraphicsImage> ui_btn_npc_left;

extern std::shared_ptr<GraphicsImage> ui_ar_dn_dn;
extern std::shared_ptr<GraphicsImage> ui_ar_dn_up;
extern std::shared_ptr<GraphicsImage> ui_ar_up_dn;
extern std::shared_ptr<GraphicsImage> ui_ar_up_up;

extern std::shared_ptr<GraphicsImage> ui_leather_mm6;
extern std::shared_ptr<GraphicsImage> ui_leather_mm7;

extern MenuType sCurrentMenuID;
void SetCurrentMenuID(MenuType);
MenuType GetCurrentMenuID();

extern ScreenType current_screen_type;
extern ScreenType prev_screen_type;

extern const IndexedArray<Color, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> ui_game_character_record_playerbuff_colors;
