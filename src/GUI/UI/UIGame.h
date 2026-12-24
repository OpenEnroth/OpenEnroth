#pragma once

#include <array>
#include <functional>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ListItemButton.h"
#include "GUI/Widgets/ListPanel.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/Slider.h"
#include "GUI/Widgets/WheelNotches.h"

#include "Library/Signals/Signal.h"

void GameUI_LoadPlayerPortraitsAndVoices();
void GameUI_ReloadPlayerPortraits(int player_id, int face_id);
void GameUI_WritePointedObjectStatusString();
void GameUI_OnPlayerPortraitLeftClick(int uPlayerID);
void buttonbox(int x, int y, std::string_view text, int col);

/**
 * Shows the Esc menu itself, in place of its page that's open, like the options, if there's one.
 */
void showGameMenu();

enum class GameMenuPlace {
    GAME_MENU_OVER_GAME, // In the middle of the 3D view.
    GAME_MENU_ALONE, // Instead of the game screen, for the main menu.
};
using enum GameMenuPlace;

/**
 * The Esc menu or one of its pages, or the main menu's load menu. It's modal over the whole game screen, so nothing of
 * that acts under it, and the game waits while it's open, see `Game::gameLoop()`.
 */
class GameMenuPage : public GUIWindow {
 public:
    /**
     * @param type                      Type of the window.
     * @param place                     Where the page shows.
     */
    explicit GameMenuPage(WindowType type, GameMenuPlace place = GAME_MENU_OVER_GAME);
    virtual ~GameMenuPage() override;

    /**
     * Goes back to the menu itself.
     */
    virtual void escape() override;

    /**
     * Closes the Esc menu.
     *
     * @param action                    What the menu is left for, like going back to the game or loading another one.
     *                                  Called right before the page closes.
     */
    void leaveMenu(const std::function<void()> &action);

    /**
     * @return                          Signal of the quick load key. Whoever opens the page does the loading.
     */
    [[nodiscard]] SignalView<> quickLoadRequested() {
        return _quickLoadRequested.view();
    }

 protected:
    /**
     * @return                          Panel of the page in the middle of the 3D view, see `ViewPanel::center()`, for a
     *                                  page over the game.
     */
    [[nodiscard]] CanvasPanel *view() {
        return _viewPanel.center();
    }

 private:
    ViewPanel _viewPanel;
    Shortcut _quickLoad{page()};
    Signal<> _quickLoadRequested{this};
};

/**
 * The menu that Esc opens over the game.
 */
class GUIWindow_GameMenu : public GameMenuPage {
 public:
    GUIWindow_GameMenu();
    virtual ~GUIWindow_GameMenu() override;

    /**
     * Emits `resumeRequested()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal for Escape and for the button that goes back to the game. Whoever opens
     *                                  the menu closes it.
     */
    [[nodiscard]] SignalView<> resumeRequested() {
        return _resumeRequested.view();
    }

    /**
     * @return                          Signal for the second click on New Game, which confirms the first one.
     */
    [[nodiscard]] SignalView<> newGameRequested() {
        return _newGameRequested.view();
    }

    /**
     * @return                          Signal for the second click on Quit, which confirms the first one.
     */
    [[nodiscard]] SignalView<> quitRequested() {
        return _quitRequested.view();
    }

 private:
    /**
     * The button whose next click acts. The first click on New Game or Quit only asks for a second one.
     */
    enum class Confirmation {
        CONFIRM_NONE,
        CONFIRM_NEW_GAME,
        CONFIRM_QUIT,
    };
    using enum Confirmation;

    /**
     * Emits the signal of a button whose first click asks for a second one, or asks for that.
     *
     * @param confirmation              The button.
     * @param question                  Status bar text that asks.
     * @param confirmed                 Signal of the button.
     */
    void confirm(Confirmation confirmation, LstrId question, Signal<> *confirmed);

 private:
    Confirmation _confirmation = CONFIRM_NONE;
    ListPanel _buttons;
    ListItemButton _newGame;
    ListItemButton _saveGame;
    ListItemButton _loadGame;
    ListItemButton _controls;
    ListItemButton _quit;
    ListItemButton _resume;
    Signal<> _resumeRequested{this};
    Signal<> _newGameRequested{this};
    Signal<> _quitRequested{this};
};

/**
 * The game's sound, turning and walking options.
 */
class GUIWindow_GameOptions : public GameMenuPage {
 public:
    GUIWindow_GameOptions();
    virtual ~GUIWindow_GameOptions() override;

    virtual void updateWidgets() override;

 private:
    Picture _background;
    std::array<Button, 3> _turnSpeeds; // 16x, 32x and smooth.
    Button _walkSound;
    Button _showDamage;
    Button _alwaysRun;
    Button _flipOnExit;
    Slider _sound;
    Slider _music;
    Slider _voice;
    Button _return;
    Button _keyBindings;
    Button _video;
};

/**
 * Button of a key binding. While it waits for a key it has the focus and takes the next key that's pressed, whichever
 * it is.
 */
class KeyBindingButton : public Button {
 public:
    void waitForKey();

    /**
     * @return                          Key that was pressed last while the button waited.
     */
    [[nodiscard]] PlatformKey key() const {
        return _key;
    }

    /**
     * @return                          Signal emitted when the key was pressed.
     */
    [[nodiscard]] SignalView<> keyChosen() {
        return _keyChosen.view();
    }

 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

 private:
    bool _waiting = false;
    PlatformKey _key = PlatformKey::KEY_NONE;
    Signal<> _keyChosen{this};
};

/**
 * The key bindings, on two pages.
 */
class GUIWindow_GameKeyBindings : public GameMenuPage {
 public:
    GUIWindow_GameKeyBindings();
    virtual ~GUIWindow_GameKeyBindings() override;

    virtual void updateWidgets() override;

    /**
     * Applies the bindings and goes back to the Esc menu, or refuses with an error sound while two actions share a
     * key.
     */
    virtual void escape() override;

    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    static constexpr int ROWS = 7; // Bindings in each of the two columns of a page.

    /**
     * @param page                      Page of bindings to show, 0 or 1.
     */
    void showPage(int page);

    /**
     * Starts listening for the key of a binding, or refuses while another one listens.
     *
     * @param index                     Index of the binding on the page.
     */
    void changeKey(int index);

    /**
     * Binds the key to the action that waited for it.
     *
     * @param key                       Key that the player pressed.
     */
    void bindKey(PlatformKey key);

    [[nodiscard]] Color keyColor(InputAction action) const;

 private:
    int _page = 0;
    InputAction _waitingAction = INPUT_ACTION_INVALID; // Whose key is being chosen.
    std::unordered_map<InputAction, PlatformKey> _keyMap; // Applied when the page closes.
    std::unordered_set<InputAction> _conflicts; // Actions that share a key.
    WheelNotches _wheelNotches;
    Button _return;
    Button _page1;
    Button _page2;
    Button _default;
    Button _options;
    std::array<KeyBindingButton, 2 * ROWS> _keys;
    std::array<Label, 2 * ROWS> _actionNames;
    std::array<Label, 2 * ROWS> _keyNames;
};

/**
 * Gamma and the 3D view's effects.
 */
class GUIWindow_GameVideoOptions : public GameMenuPage {
 public:
    GUIWindow_GameVideoOptions();
    virtual ~GUIWindow_GameVideoOptions() override;

    virtual void updateWidgets() override;

 private:
    /**
     * Shows the 3D view at the current gamma as the preview.
     */
    void updateGammaPreview();

 private:
    Button _return;
    Slider _gamma;
    Button _bloodSplats;
    Button _coloredLights;
    Button _tinting;
    Picture _gammaPreview;
    Label _gammaText;
};

class GraphicsImage;
extern std::shared_ptr<GraphicsImage> game_ui_statusbar;
extern std::shared_ptr<GraphicsImage> game_ui_rightframe;
extern std::shared_ptr<GraphicsImage> game_ui_topframe;
extern std::shared_ptr<GraphicsImage> game_ui_leftframe;
extern std::shared_ptr<GraphicsImage> game_ui_bottomframe;

extern std::shared_ptr<GraphicsImage> game_ui_monster_hp_green;
extern std::shared_ptr<GraphicsImage> game_ui_monster_hp_yellow;
extern std::shared_ptr<GraphicsImage> game_ui_monster_hp_red;
extern std::shared_ptr<GraphicsImage> game_ui_monster_hp_background;
extern std::shared_ptr<GraphicsImage> game_ui_monster_hp_border_left;
extern std::shared_ptr<GraphicsImage> game_ui_monster_hp_border_right;

extern std::shared_ptr<GraphicsImage> game_ui_minimap_frame;    // 5079D8
extern std::shared_ptr<GraphicsImage> game_ui_minimap_compass;  // 5079B4
extern std::array<std::shared_ptr<GraphicsImage>, 8> game_ui_minimap_dirs;

extern std::shared_ptr<GraphicsImage> game_ui_menu_options;

extern std::shared_ptr<GraphicsImage> game_ui_tome_storyline;
extern std::shared_ptr<GraphicsImage> game_ui_tome_calendar;
extern std::shared_ptr<GraphicsImage> game_ui_tome_maps;
extern std::shared_ptr<GraphicsImage> game_ui_tome_autonotes;
extern std::shared_ptr<GraphicsImage> game_ui_tome_quests;

extern std::shared_ptr<GraphicsImage> game_ui_btn_rest;
extern std::shared_ptr<GraphicsImage> game_ui_btn_cast;
extern std::shared_ptr<GraphicsImage> game_ui_btn_zoomin;
extern std::shared_ptr<GraphicsImage> game_ui_btn_zoomout;
extern std::shared_ptr<GraphicsImage> game_ui_btn_quickref;
extern std::shared_ptr<GraphicsImage> game_ui_btn_settings;

extern std::array<std::shared_ptr<GraphicsImage>, 5> game_ui_options_controls;

extern std::shared_ptr<GraphicsImage> game_ui_evtnpc;  // 50795C

extern std::array<std::array<std::shared_ptr<GraphicsImage>, 56>, 4> game_ui_player_faces;
extern std::shared_ptr<GraphicsImage> game_ui_player_face_eradicated;
extern std::shared_ptr<GraphicsImage> game_ui_player_face_dead;

extern std::shared_ptr<GraphicsImage> game_ui_player_selection_frame;  // 50C98C
extern std::shared_ptr<GraphicsImage> game_ui_player_alert_yellow;     // 5079C8
extern std::shared_ptr<GraphicsImage> game_ui_player_alert_red;        // 5079CC
extern std::shared_ptr<GraphicsImage> game_ui_player_alert_green;      // 5079D0

extern std::shared_ptr<GraphicsImage> game_ui_bar_red;
extern std::shared_ptr<GraphicsImage> game_ui_bar_yellow;
extern std::shared_ptr<GraphicsImage> game_ui_bar_green;
extern std::shared_ptr<GraphicsImage> game_ui_bar_blue;

extern std::shared_ptr<GraphicsImage> game_ui_playerbuff_pain_reflection;
extern std::shared_ptr<GraphicsImage> game_ui_playerbuff_hammerhands;
extern std::shared_ptr<GraphicsImage> game_ui_playerbuff_preservation;
extern std::shared_ptr<GraphicsImage> game_ui_playerbuff_bless;

extern int game_ui_wizardEye;
extern int game_ui_torchLight;

extern bool bFlashHistoryBook;
extern bool bFlashAutonotesBook;
extern bool bFlashQuestBook;

struct OptionsMenuSkin {
    std::shared_ptr<GraphicsImage> uTextureID_Background;                 // 507C60
    std::shared_ptr<GraphicsImage> uTextureID_TurnSpeed[3];               // 507C64
    std::shared_ptr<GraphicsImage> uTextureID_ArrowLeft;                  // 507C70
    std::shared_ptr<GraphicsImage> uTextureID_ArrowRight;                 // 507C74
    std::shared_ptr<GraphicsImage> uTextureID_unused_0;                   // 507C78
    std::shared_ptr<GraphicsImage> uTextureID_unused_1;                   // 507C7C
    std::shared_ptr<GraphicsImage> uTextureID_unused_2;                   // 507C80
    std::shared_ptr<GraphicsImage> uTextureID_FlipOnExit;                 // 507C84
    std::shared_ptr<GraphicsImage> uTextureID_SoundLevels[10];            // 507C88
    std::shared_ptr<GraphicsImage> uTextureID_AlwaysRun;                  // 507CB0
    std::shared_ptr<GraphicsImage> uTextureID_WalkSound;                  // 507CB4
    std::shared_ptr<GraphicsImage> uTextureID_ShowDamage;                 // 507CB8
};
extern OptionsMenuSkin options_menu_skin;  // 507C60
