#pragma once

#include <array>
#include <cstdint>
#include <list>
#include <memory>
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

#include "Library/Signals/SignalEndpoint.h"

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
class Gui;
class Widget;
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

class GUIWindow : public SignalEndpoint {
 public:
    GUIWindow(WindowType windowType, Pointi position, Sizei dimensions, std::string_view hint = {});
    virtual ~GUIWindow();

    // no copying
    GUIWindow(const GUIWindow& other) = delete;
    GUIWindow& operator=(const GUIWindow& other) = delete;

    /**
     * @return                          Widget tree of this window, or null for a window that only draws over whatever
     *                                  screen is under it, in that screen's layout, like a popup.
     */
    virtual Gui *gui() {
        return nullptr;
    }

    /**
     * @return                          Whether the window is modal, so that the windows under it take no hotkeys.
     */
    [[nodiscard]] bool isModal() const {
        return _modal;
    }

    /**
     * Does what Escape does in the window, like closing it. The window's exit button calls it too.
     *
     * @return                          Whether the window took the Escape. One that doesn't leaves it to the windows
     *                                  under it, see `escapeTopWindow()`.
     */
    virtual bool escape() {
        return false;
    }

    /**
     * @return                          Every widget of the window, depth first in the order they were added. Tests
     *                                  find the widgets by id, and the buttons among them take their hotkeys, see
     *                                  `GUI_HandleHotkey()`.
     */
    [[nodiscard]] std::vector<Widget *> widgets();

    bool Contains(unsigned int x, unsigned int y);

    static void InitializeGUI();
    static void DrawText(GUIFont *font, Pointi position, Color color, std::string_view text, Recti frameRect, int maxY = 0, Color shadowColor = colorTable.Black);

    virtual void Update() {}

    Recti frameRect;
    WindowType eWindowType = WINDOW_NULL;
    int field_24 = 0;
    WindowInputStatus keyboard_input_status = WINDOW_INPUT_NONE;
    std::string sHint;

    std::shared_ptr<Io::Mouse> mouse = nullptr;

 protected:
    void setModal(bool modal) {
        _modal = modal;
    }

    /**
     * @return                          The window's widgets that no panel holds, in the order they were added. Those
     *                                  are the widgets of its tree, see `gui()`.
     */
    [[nodiscard]] virtual std::vector<Widget *> topLevelWidgets();

 private:
    bool _modal = false;
};

extern std::list<GUIWindow*> lWindowList;

/**
 * @return                              The topmost window that has a widget tree, or null when there is none.
 */
[[nodiscard]] GUIWindow *topScreenWindow();

class WindowManager {
 public:
    WindowManager() {}
    virtual ~WindowManager() {}

    void DeleteAllVisibleWindows();
};

extern WindowManager windowManager;

// main menu ui
void MainMenuUI_LoadFontsAndSomeStuff();
void UI_Create();

// game ui

/**
 * @param time                          Time span.
 * @return                              The span in days and hours, with minutes when it's under a day and seconds
 *                                      when it's under an hour, like "2 Days 3 Hours".
 */
[[nodiscard]] std::string MakeDateTimeString(Duration time);

// character ui

/**
 * @offset 0x417AD4
 */
Color GetSkillColor(Class uPlayerClass, Skill uPlayerSkillType, Mastery skill_mastery);

void GUI_UpdateWindows();
Color GetConditionDrawColor(Condition uConditionIdx);
Color UI_GetHealthManaAndOtherQualitiesStringColor(int current_pos, int base_pos);
int GetSizeInInventorySlots(int uNumPixels);
/**
 * Presses the button of the topmost window whose hotkey the key is. A button takes its hotkey while it's shown and
 * enabled, as a Qt shortcut does, and of two buttons of a window with the same hotkey the first in
 * `GUIWindow::widgets()` wins. The windows of a widget tree that isn't shown and the windows under a modal window take
 * no hotkeys.
 *
 * @param hotkey                        Key that was pressed.
 * @return                              Whether a button was pressed.
 */
bool GUI_HandleHotkey(PlatformKey hotkey);

/**
 * Calls `escape()` of the windows from the top down, until one takes the Escape. The windows of a widget tree that
 * isn't shown and the windows under a modal window don't get it. It's the command of the Escape key, and game code
 * posts it to close whatever window is on top.
 */
void escapeTopWindow();
void GUI_ReplaceHotkey(PlatformKey oldKey, PlatformKey newKey, char bFirstCall);
void SetUserInterface(PartyAlignment alignment);
void CreateMsgScrollWindow(ItemId mscroll_id);
void CreateScrollWindow();
void DialogueEnding();

/**
 * Closes the targeted spell window and returns to the game screen, except over the character screen, where it only
 * resets the cursor.
 */
void closeTargetedSpellWindow();

/**
 * Closes the house, the menu and the chest and returns to the game screen unpaused. Closes the targeted spell window
 * too, except over the character screen, where it only resets the cursor. Makes the next character who can act the
 * active one, if the active one can't act or is recovering.
 */
void onEscape();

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

extern std::shared_ptr<GraphicsImage> ui_leather_mm6;
extern std::shared_ptr<GraphicsImage> ui_leather_mm7;

extern MenuType sCurrentMenuID;
void SetCurrentMenuID(MenuType);
MenuType GetCurrentMenuID();

extern ScreenType current_screen_type;
extern ScreenType prev_screen_type;

extern const IndexedArray<Color, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> ui_game_character_record_playerbuff_colors;
