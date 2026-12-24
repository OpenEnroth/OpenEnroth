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

#include "GUI/Widgets/Layer.h"

#include "Core/Time/Time.h"

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Size.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Utility/IndexedArray.h"

class GUIFont;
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
 * Screen of the game. It owns its widgets and its logic, and the layer that its widgets are on. The windows are in
 * `lWindowList`, topmost first.
 */
class GUIWindow : public SignalEndpoint {
 public:
    /**
     * @param windowType                Type of the window.
     * @param position                  Vanilla's position of the window.
     * @param dimensions                Vanilla's size of the window.
     * @param layer                     Layer for the window's widgets, or null for a window that has none. That one
     *                                  draws over whatever screen is under it, in that screen's layout, like a message
     *                                  scroll, or fills the interface's area by itself, like a movie.
     */
    GUIWindow(WindowType windowType, Pointi position, Sizei dimensions, std::unique_ptr<Layer> layer = nullptr);
    virtual ~GUIWindow() override;

    /**
     * @return                          Layer the window's widgets are on, or null.
     */
    [[nodiscard]] Layer *layer() const {
        return _layer.get();
    }

    /**
     * Brings the window's widgets up to date with the game, see `Layer::updating()`. What can't change while the window
     * is open belongs in the constructor.
     */
    virtual void updateWidgets() {}

    /**
     * Paints the window, which is its widgets unless it says otherwise.
     */
    virtual void paint();

    /**
     * Does what Escape does in the window, like closing it. The window's exit button calls it too.
     */
    virtual void escape() {}

    /**
     * Called once, at the key press, when the player ends the text input that the window started, see
     * `KeyboardInputHandler::StartTextInput()`. `KeyboardInputHandler::GetTextInput()` has the text then.
     *
     * @param result                    Whether the player confirmed the text or cancelled it.
     */
    virtual void textInputFinishedEvent(TextInputResult result) {}

    static void InitializeGUI();
    static void DrawText(GUIFont *font, Pointi position, Color color, std::string_view text, Recti frameRect, int maxY = 0, Color shadowColor = colorTable.Black);

    Recti frameRect;
    WindowType eWindowType = WINDOW_NULL;

 private:
    std::unique_ptr<Layer> _layer;
};

/**
 * Deleter of the windows' owners, which hides a window's layer before it's destroyed, as `QWidget::close()` does: the
 * window under it is the active one before the window's widgets go.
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
 * @return                              The window of the top layer, see `Gui::topLayer()`, or null. It gets the keys
 *                                      and the mouse.
 */
[[nodiscard]] GUIWindow *activeWindow();

/**
 * @return                              The window of the base layer that's on screen, see `Gui::baseLayer()`, or null.
 *                                      The windows over it show their widgets on it.
 */
[[nodiscard]] GUIWindow *baseWindow();

/**
 * @return                              Whether the active window is modal, see `Layer::setModal()`, like the Esc menu.
 */
[[nodiscard]] bool isModalWindowActive();

/**
 * Closes every window over the game screen and goes back to it. Also drops the deferred input and unloads the movie.
 */
void closeAllWindows();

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

/**
 * Paints the layers on screen, see `Gui::paint()`, then the windows without a layer, from the bottom one up, and then
 * the popup of a right mouse button that's held.
 */
void paintWindows();
Color GetConditionDrawColor(Condition uConditionIdx);
Color UI_GetHealthManaAndOtherQualitiesStringColor(int current_pos, int base_pos);
int GetSizeInInventorySlots(int uNumPixels);

/**
 * Emits the timeouts of the timers that are due, see `GuiTimer`, and then runs the frame's deferred calls, see
 * `DeferredCalls`. Calls deferred to the next frame run in the next call, before the input that comes until then, and
 * the input among them waits for as long as a modal window is active. A loop calls this once a frame after it delivered
 * the platform's events, the part of `QCoreApplication::processEvents()` that isn't in here.
 *
 * @param stop                          Checked before each deferred call, see `DeferredCalls::runAll()`. Empty to run
 *                                      them all.
 */
void processGuiEvents(const std::function<bool()> &stop = {});

/**
 * Calls `escape()` of the active window, see `activeWindow()`, for game code that closes whatever window is on top.
 */
void escapeTopWindow();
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
