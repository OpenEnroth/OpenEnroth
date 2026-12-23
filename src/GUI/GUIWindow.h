#pragma once

#include <array>
#include <cstdint>
#include <functional>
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

#include "GUI/Widgets/WidgetWindow.h"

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
class Shortcut;
class Widget;
struct WidgetKeyEvent;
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

/**
 * Window of the game. A window with a widget tree is one of the tree's windows, see `WidgetWindow::gui()`, and one
 * without draws over whatever screen is under it, in that screen's layout, like a popup. The windows are in
 * `lWindowList`, topmost first.
 */
class GUIWindow : public WidgetWindow {
 public:
    GUIWindow(WindowType windowType, Pointi position, Sizei dimensions, std::string_view hint = {});
    virtual ~GUIWindow();

    /**
     * @return                          Whether the window's tree is laid out at a whole scale, for art that is only
     *                                  scaled by whole steps, like Arcomage's board, see `updateUiPresentation()`.
     */
    [[nodiscard]] virtual bool scalesInWholeSteps() const {
        return false;
    }

    /**
     * Does what Escape does in the window, like closing it. The window's exit button calls it too.
     *
     * @return                          Whether the window took the Escape. One that doesn't leaves it to the windows
     *                                  under it, see `escapeFrom()`.
     */
    virtual bool escape() {
        return false;
    }

    /**
     * Called for a key that neither a shortcut nor the window's focus widget and the panels above it took, as a key
     * reaches a Qt window last, see `deliverKeyPress()`. Escape calls `escapeFrom()` with the window where the frame
     * runs deferred calls. The dialog select key clicks the window's shown default button, see `Button::setDefault()`,
     * as `QDialog` does, unless the window takes text. A held key does nothing again.
     *
     * @param event                     The press.
     * @return                          Whether the key was handled.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event);

    static void InitializeGUI();
    static void DrawText(GUIFont *font, Pointi position, Color color, std::string_view text, Recti frameRect, int maxY = 0, Color shadowColor = colorTable.Black);

    virtual void Update() {}

    Recti frameRect;
    WindowType eWindowType = WINDOW_NULL;
    int field_24 = 0;
    WindowInputStatus keyboard_input_status = WINDOW_INPUT_NONE;
    std::string sHint;

    std::shared_ptr<Io::Mouse> mouse = nullptr;
};

/**
 * Deleter of the windows' owners, which hides a window before it's destroyed, as `QWidget::close()` does: the window
 * under it is the active one before the window's widgets go.
 */
struct WindowDeleter {
    WindowDeleter() = default;

    template<class T>
    WindowDeleter(std::default_delete<T>) {} // NOLINT: intentionally implicit, a window made with `std::make_unique()` goes to an owner.

    void operator()(GUIWindow *window) const;
};

/**
 * Owner of a window, see `WindowDeleter`.
 */
template<class T>
using WindowPtr = std::unique_ptr<T, WindowDeleter>;

extern std::list<GUIWindow*> lWindowList;

/**
 * @return                              The active window, as `QApplication::activeWindow()`: the topmost shown window
 *                                      that has a widget tree, or null. It gets the keys and the mouse and its tree is
 *                                      drawn, see `activeGui()`. Within its tree it's `Gui::activeWindow()`.
 */
[[nodiscard]] GUIWindow *activeWindow();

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
 * @param event                         The press.
 * @return                              Whether the active window's focus widget or a panel above it wants a key as a
 *                                      key press, so that no shortcut takes it, as Qt's `QEvent::ShortcutOverride`,
 *                                      see `Gui::shortcutOverride()`.
 */
[[nodiscard]] bool focusOverridesShortcuts(const WidgetKeyEvent &event);

/**
 * Activates the shortcut that a key is bound to in the topmost window that has one, as Qt's shortcut map does before
 * the key reaches a widget, see `Shortcut`. The windows go from the active one down, see `activeWindow()`, and only
 * the shown windows of its tree take shortcuts. A window that loses its shortcuts to a modal one over it, see
 * `Gui::blockedInput()`, takes only those of `SHORTCUT_APPLICATION`.
 * When the key is bound to more than one enabled shortcut of the first window that has one, none of them acts and the
 * clash is logged, and the key goes on to the focus as a key that no shortcut took. A held key takes the shortcut
 * without activating it when it doesn't repeat, see `Shortcut::setAutoRepeat()`.
 *
 * @param event                         The press.
 * @return                              Whether a shortcut took the key.
 */
bool activateShortcut(const WidgetKeyEvent &event);

/**
 * Gives a key press to the active window, see `activeWindow()`, as Qt does: to the window's focus widget and then to
 * the panels above it until one takes it, see `Gui::keyPress()`, and then to the window, see
 * `GUIWindow::keyPressEvent()`. The window is the one that is active when the key comes, also in the first frame of a
 * screen, before the screen is drawn.
 *
 * @param event                         The press.
 * @return                              Whether a widget or the window took the key.
 */
bool deliverKeyPress(const WidgetKeyEvent &event);

/**
 * Runs the interface's input of a pass of a loop, after the platform's events, as Qt's event loop does: lets the
 * active tree know where the mouse is, see `activeGui()` and `Gui::updateHover()`, emits the timeouts of the timers
 * that are due, see `GuiTimer`, and runs the deferred calls of the frame.
 *
 * @param stop                          Checked before each deferred call, see `DeferredCalls::runAll()`. Empty to run
 *                                      them all.
 */
void runGuiInput(const std::function<bool()> &stop = {});

/**
 * Calls `escape()` of a window and then of the shown windows under it in its tree, until one takes the Escape. A
 * window that loses Escape to a modal one, see `Gui::blockedInput()`, doesn't get it.
 *
 * @param window                        Window that got the Escape.
 */
void escapeFrom(GUIWindow *window);

/**
 * Gives Escape to the active window, see `escapeFrom()` and `activeWindow()`. Game code posts it to close whatever
 * window is on top.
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

extern WindowPtr<GUIWindow> pPrimaryWindow;
extern WindowPtr<GUIWindow> pGUIWindow_CurrentMenu;
extern WindowPtr<GUIWindow_Chest> pGUIWindow_CurrentChest;
extern WindowPtr<GUIWindow_House> window_SpeakInHouse;
extern WindowPtr<GUIWindow> pDialogueWindow;
extern WindowPtr<GUIWindow_MessageScroll> pGUIWindow_ScrollWindow;
extern WindowPtr<TargetedSpellUI> pGUIWindow_CastTargetedSpell;
extern WindowPtr<GUIWindow_GameOver> pGameOverWindow;
extern WindowPtr<GUIWindow_BranchlessDialogue> pGUIWindow_BranchlessDialogue;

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
