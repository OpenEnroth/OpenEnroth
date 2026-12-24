#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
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

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/Shortcut.h"

#include "Core/Time/Time.h"

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Size.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Utility/IndexedArray.h"

class GUIFont;
class GUIWindow_House;
class GUIWindow_Chest;
class GUIWindow_BranchlessDialogue;
class GUIWindow_GameOver;
class MovieWindow;
class Character;
struct NPCData;
class GraphicsImage;
class TargetedSpellUI;
struct Item;

/**
 * Size of vanilla's screen in art pixels, the smallest window that a screen has to fit at a scale of 1.
 */
inline constexpr Sizei LEGACY_SCREEN_SIZE = {640, 480};

/**
 * The scales of the interface, see `Gui::setScale()`.
 */
inline constexpr std::array<float, 7> GUI_SCALES = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f};

/**
 * Those of them that show the art in whole pixels, for a screen that draws in vanilla's coordinates.
 */
inline constexpr std::array<float, 4> GUI_WHOLE_SCALES = {1.0f, 2.0f, 3.0f, 4.0f};

/**
 * Screen of the game. It isn't a widget, it owns widgets and the screen's logic.
 *
 * Resetting the `WindowPtr` that owns a window closes it, see `close()`. That is safe in the window's own handlers.
 *
 * A window puts its `page()` into the tree of `gui()`, and more pages when its widgets go to more than one place.
 */
class GUIWindow : public SignalEndpoint {
 public:
    GUIWindow();
    virtual ~GUIWindow() override;

    /**
     * @param widget                    Any widget.
     * @return                          The window that the widget is the `page()` of, or null when it isn't one.
     */
    [[nodiscard]] static GUIWindow *forPage(Widget *widget);

    /**
     * @return                          Page that stands for the window: it takes input and is drawn with it. The
     *                                  window's hotkeys belong to it.
     */
    [[nodiscard]] GridPanel *page() {
        return &_page;
    }

    [[nodiscard]] const GridPanel *page() const {
        return &_page;
    }

    /**
     * @return                          What `currentScreenType()` says while the window is on top, or none for a window
     *                                  that counts as the screen under it.
     */
    [[nodiscard]] std::optional<ScreenType> screenType() const {
        return _screenType;
    }

    /**
     * @return                          Whether the mouse cursor shows while the window fills the interface.
     */
    [[nodiscard]] virtual bool showsCursor() const {
        return true;
    }

    /**
     * Brings the window's widgets up to date with the game, see `Gui::updating()`. What can't change while the
     * window is open belongs in the constructor. A window that's hidden, or under one that fills the interface, isn't
     * updated.
     */
    virtual void updateWidgets() {}

    /**
     * @return                          What the status bar tells the player to do while the window is on top, in place
     *                                  of the status, or nothing.
     */
    [[nodiscard]] virtual std::optional<std::string> statusPrompt() const {
        return std::nullopt;
    }

    /**
     * Paints what's under the widgets of `page()`.
     *
     * @param renderer                  Renderer to draw with.
     */
    virtual void paint(Renderer *renderer) {}

    /**
     * @param event                     Turn of the mouse wheel over `page()` that no widget took.
     * @return                          Whether the window takes it.
     */
    virtual bool wheelEvent(const PlatformWheelEvent *event) {
        return false;
    }

    /**
     * @param point                     Point in window pixels, over `page()`, where no widget of it has a popup.
     * @return                          What the popup for a right press there is about, see `PopupSource`.
     */
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) {
        return std::nullopt;
    }

    /**
     * Does what Escape does in the window, like closing it. The window's exit button calls it too.
     */
    virtual void escape() {}

    /**
     * Takes the window's pages out of the interface, and gives the window to `Gui::deleteLater()`. Only its owner calls
     * it, see `WindowPtr`. A window that has more to do when it closes overrides it, and calls this one first.
     */
    virtual void close();

    static void InitializeGUI();
    static void DrawText(GUIFont *font, const ArtScale &art, Pointi position, Color color, std::string_view text, Recti frameRect, int maxY = 0, Color shadowColor = colorTable.Black);

 protected:
    /**
     * Puts `page()` over everything else, for a window that fills the interface. While the window is shown, the scale
     * is chosen for it.
     *
     * @param scales                    Scales that the window can have, see `Gui::setScale()`.
     */
    void showAsRootPage(std::span<const float> scales = GUI_SCALES);

    void setScreenType(ScreenType type) {
        _screenType = type;
    }

    /**
     * Calls `escape()` when Escape is pressed and no widget with the focus uses it, while `page()` is live.
     */
    void takeEscape();

    /**
     * Takes one of the window's widgets out of the panel it's in, if any, for `close()`.
     *
     * @param widget                    Widget to take out.
     */
    static void takeOut(Widget *widget);

 private:
    class Page : public GridPanel, public PopupSource {
     public:
        explicit Page(GUIWindow *window) : _window(window) {}

        [[nodiscard]] GUIWindow *window() const {
            return _window;
        }

        [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override {
            return _window->popupSubjectAt(point);
        }

     protected:
        virtual void paint(Renderer *renderer) override;
        virtual void paintBackground(Renderer *renderer) override {
            _window->paint(renderer);
        }
        virtual bool wheelEvent(const PlatformWheelEvent *event) override {
            return _window->wheelEvent(event);
        }

     private:
        GUIWindow *_window;
    };

    std::optional<ScreenType> _screenType;
    Page _page{this};
    Shortcut _escape{&_page};
};

/**
 * Deleter of the windows' owners, which closes the window, see `GUIWindow::close()`.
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

/**
 * @return                              The topmost window whose page takes input, see `Gui::isLive()`, or null.
 */
[[nodiscard]] GUIWindow *activeWindow();

/**
 * @return                              The window that fills the interface now, see `GUIWindow::showAsRootPage()`, or
 *                                      null.
 */
[[nodiscard]] GUIWindow *baseWindow();

/**
 * @return                              Type of the topmost window that shows and has one, see
 *                                      `GUIWindow::screenType()`, or `SCREEN_VIDEO` when there is none, like at
 *                                      startup.
 */
[[nodiscard]] ScreenType currentScreenType();

/**
 * Closes every window over the game screen and goes back to it. Also closes the popup and unloads the movie.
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
 * Paints the interface, see `Gui::paint()`, and the debug text over the game screen.
 */
void paintWindows();
Color GetConditionDrawColor(Condition uConditionIdx);
Color UI_GetHealthManaAndOtherQualitiesStringColor(int current_pos, int base_pos);
int GetSizeInInventorySlots(int uNumPixels);

/**
 * Calls `escape()` of the active window, see `activeWindow()`, for game code that closes whatever window is on top.
 */
void escapeTopWindow();
void SetUserInterface(PartyAlignment alignment);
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
extern WindowPtr<TargetedSpellUI> pGUIWindow_CastTargetedSpell;
extern WindowPtr<GUIWindow_GameOver> pGameOverWindow;
extern WindowPtr<GUIWindow_BranchlessDialogue> pGUIWindow_BranchlessDialogue;
extern WindowPtr<MovieWindow> pMovieWindow; // Movie over the running game, see `playMovie()`.

extern Color ui_mainmenu_copyright_color;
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


extern std::shared_ptr<GraphicsImage> ui_btn_npc_right;
extern std::shared_ptr<GraphicsImage> ui_btn_npc_left;

extern std::shared_ptr<GraphicsImage> ui_leather_mm6;
extern std::shared_ptr<GraphicsImage> ui_leather_mm7;


extern const IndexedArray<Color, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> ui_game_character_record_playerbuff_colors;
