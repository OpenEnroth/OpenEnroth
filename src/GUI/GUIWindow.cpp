#include "GUI/GUIWindow.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <string>
#include <sstream>
#include <utility>
#include <list>
#include <memory>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/AssetsManager.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Random/Random.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Timer.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIBranchlessDialogue.h"
#include "GUI/UI/UIGameOver.h"
#include "GUI/UI/UISpell.h"
#include "GUI/UI/UIMessageScroll.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/GuiTimer.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/Widget.h"

#include "Io/InputEnums.h"
#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Library/Serialization/EnumSerialization.h"
#include "Library/Logger/Logger.h"
#include "Library/Signals/DeferredCalls.h"

#include "Core/Serialization/PlatformKeySerialization.h"

std::unique_ptr<GUIWindow> pPrimaryWindow;
std::unique_ptr<GUIWindow> pGUIWindow_CurrentMenu;
std::unique_ptr<GUIWindow_Chest> pGUIWindow_CurrentChest;
std::unique_ptr<GUIWindow_House> window_SpeakInHouse;
std::unique_ptr<GUIWindow> pDialogueWindow;
std::unique_ptr<GUIWindow_MessageScroll> pGUIWindow_ScrollWindow; // reading a message scroll
std::unique_ptr<TargetedSpellUI> pGUIWindow_CastTargetedSpell;
std::unique_ptr<GUIWindow_GameOver> pGameOverWindow;
std::unique_ptr<GUIWindow_BranchlessDialogue> pGUIWindow_BranchlessDialogue;

std::list<GUIWindow*> lWindowList;

MenuType sCurrentMenuID;

ScreenType current_screen_type = SCREEN_VIDEO;
ScreenType prev_screen_type;

std::shared_ptr<GraphicsImage> ui_exit_cancel_button_background;
std::shared_ptr<GraphicsImage> game_ui_right_panel_frame;
std::shared_ptr<GraphicsImage> dialogue_ui_x_ok_u;
std::shared_ptr<GraphicsImage> dialogue_ui_x_x_u;

std::shared_ptr<GraphicsImage> ui_buttdesc2;
std::shared_ptr<GraphicsImage> ui_buttyes2;

std::shared_ptr<GraphicsImage> ui_btn_npc_right;
std::shared_ptr<GraphicsImage> ui_btn_npc_left;

std::shared_ptr<GraphicsImage> ui_leather_mm6;
std::shared_ptr<GraphicsImage> ui_leather_mm7;

std::array<int, 28> possibleAddressingAwardBits = {{1,  2,  3,  4,  5,  7,  32, 33, 36, 37,
                                                    38, 40, 41, 42, 43, 45, 46, 47, 48, 49,
                                                    50, 51, 52, 53, 54, 55, 56, 60}};

constinit const IndexedArray<Color, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> ui_game_character_record_playerbuff_colors = {
    {CHARACTER_BUFF_RESIST_AIR,         colorTable.Anakiwa},
    {CHARACTER_BUFF_BLESS,              colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_BODY,        colorTable.FlushOrange},
    {CHARACTER_BUFF_RESIST_EARTH,       colorTable.Gray},
    {CHARACTER_BUFF_FATE,               colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_FIRE,        colorTable.DarkOrange},
    {CHARACTER_BUFF_HAMMERHANDS,        colorTable.FlushOrange},
    {CHARACTER_BUFF_HASTE,              colorTable.DarkOrange},
    {CHARACTER_BUFF_HEROISM,            colorTable.Mercury},
    {CHARACTER_BUFF_RESIST_MIND,        colorTable.PurplePink},
    {CHARACTER_BUFF_PAIN_REFLECTION,    colorTable.MoonRaker},
    {CHARACTER_BUFF_PRESERVATION,       colorTable.Mercury},
    {CHARACTER_BUFF_REGENERATION,       colorTable.FlushOrange},
    {CHARACTER_BUFF_SHIELD,             colorTable.Anakiwa},
    {CHARACTER_BUFF_STONESKIN,          colorTable.Gray},
    {CHARACTER_BUFF_ACCURACY,           colorTable.PaleCanary},
    {CHARACTER_BUFF_ENDURANCE,          colorTable.PaleCanary},
    {CHARACTER_BUFF_INTELLIGENCE,       colorTable.PaleCanary},
    {CHARACTER_BUFF_LUCK,               colorTable.PaleCanary},
    {CHARACTER_BUFF_STRENGTH,           colorTable.PaleCanary},
    {CHARACTER_BUFF_PERSONALITY,        colorTable.PaleCanary},
    {CHARACTER_BUFF_SPEED,              colorTable.PaleCanary},
    {CHARACTER_BUFF_RESIST_WATER,       colorTable.AzureRadiance},
    {CHARACTER_BUFF_WATER_WALK,         colorTable.AzureRadiance},
};

void SetCurrentMenuID(MenuType uMenu) {
    sCurrentMenuID = uMenu;
}

MenuType GetCurrentMenuID() {
    return sCurrentMenuID;
}

bool PauseGameDrawing() {
    if (auto *screen = dynamic_cast<GameScreenGui *>(Gui::active()); screen && screen->showsWorldAroundView())
        return false;

    if (current_screen_type != SCREEN_GAME &&
        current_screen_type != SCREEN_NPC_DIALOGUE &&
        current_screen_type != SCREEN_CHANGE_LOCATION) {
        if (current_screen_type == SCREEN_INPUT_BLV) return false; // uCurrentHouse_Animation;
        if (current_screen_type != SCREEN_BRANCHLESS_NPC_DIALOG) return true;
    }
    return false;
}

bool focusOverridesShortcuts(const WidgetKeyEvent &event) {
    GUIWindow *window = activeWindow();
    return window && window->gui()->shortcutOverride(event);
}

bool activateShortcut(const WidgetKeyEvent &event) {
    GUIWindow *active = activeWindow();
    if (!active)
        return false;

    Gui *gui = active->gui();
    bool underModal = false;
    for (auto pos = std::ranges::find(lWindowList, active); pos != lWindowList.end(); ++pos) {
        GUIWindow *window = *pos;
        if (window->gui() != gui || !window->isVisible())
            continue;

        std::vector<Shortcut *> matches;
        for (Shortcut *shortcut : window->shortcuts())
            if ((!underModal || shortcut->context() == SHORTCUT_APPLICATION) && shortcut->isEnabled() && shortcut->matches(event))
                matches.push_back(shortcut);
        if (matches.size() == 1) {
            if (!event.isAutoRepeat || matches[0]->autoRepeat())
                matches[0]->activate();
            return true;
        }
        if (matches.size() > 1) {
            MM_WARNING("Key '{}' is bound to {} shortcuts of the window '{}', none of them acts", toString(event.key),
                       matches.size(), toString(window->eWindowType));
            return false;
        }

        underModal = underModal || window->isModal();
    }
    return false;
}

bool deliverKeyPress(const WidgetKeyEvent &event) {
    GUIWindow *window = activeWindow();
    return window && (window->gui()->keyPress(event) || window->keyPressEvent(event));
}

void runGuiInput(const std::function<bool()> &stop) {
    if (Gui *gui = Gui::active())
        gui->updateHover(mouse->position());
    GuiTimer::runTimers();
    deferredCalls().runAll(stop);
}

/**
 * Calls `escape()` of a window and then of the windows under it, until one takes the Escape. The windows of other
 * widget trees and the windows under a modal window don't get it.
 *
 * @param window                        Window that got the Escape.
 */
static void escapeFrom(GUIWindow *window) {
    Gui *gui = window->gui();
    for (auto pos = std::ranges::find(lWindowList, window); pos != lWindowList.end(); ++pos) {
        if (Gui *windowGui = (*pos)->gui(); windowGui && windowGui != gui)
            continue;
        if ((*pos)->escape())
            return;
        if ((*pos)->isModal())
            break;
    }
}

bool GUIWindow::keyPressEvent(const WidgetKeyEvent &event) {
    if (event.isAutoRepeat)
        return false;

    if (event.matches(INPUT_ACTION_ESCAPE)) {
        defer([this] { escapeFrom(this); }, DEFERRED_CALL_INPUT);
        return true;
    }

    if (event.matches(INPUT_ACTION_DIALOG_PRESS) && keyboard_input_status == WINDOW_INPUT_NONE) {
        for (Widget *widget : widgets()) {
            if (auto *button = dynamic_cast<Button *>(widget); button && button->isDefault() && button->isVisible()) {
                if (button->isEnabled())
                    button->click();
                return true;
            }
        }
    }
    return false;
}

void escapeTopWindow() {
    for (GUIWindow *window : lWindowList) {
        if (Gui *gui = window->gui(); gui && Gui::active() && gui != Gui::active()) // No tree is shown in the first frame after the shown one closed, like the main menu's before the game.
            continue;
        if (window->escape())
            return;
        if (window->isModal())
            break;
    }
}

static void appendWidgetTree(Widget *widget, std::vector<Widget *> *result) {
    result->push_back(widget);
    for (Widget *child : widget->children())
        appendWidgetTree(child, result);
}

std::vector<Widget *> GUIWindow::widgets() {
    std::vector<Widget *> result;
    for (Widget *widget : topLevelWidgets())
        appendWidgetTree(widget, &result);
    return result;
}

std::vector<Shortcut *> GUIWindow::shortcuts() {
    std::vector<Shortcut *> result = _shortcuts;
    for (Widget *widget : widgets())
        std::ranges::copy(widget->shortcuts(), std::back_inserter(result));
    return result;
}

std::vector<Widget *> GUIWindow::topLevelWidgets() {
    Gui *gui = this->gui();
    if (!gui)
        return {};
    return std::vector<Widget *>(gui->widgets().begin(), gui->widgets().end());
}

void GUIWindow::setVisible(bool visible) {
    _visible = visible;
    if (Gui *gui = this->gui())
        gui->activeFocusScopeChanged();
}

GUIWindow::~GUIWindow() {
    lWindowList.remove(this);
    // TODO(captainurist): logger can be NULL here if we're called from cxa_finalize.
    MM_TRACE("Release window: {}", toString(eWindowType));
}

std::string MakeDateTimeString(Duration time) {
    CivilDuration d = time.toCivilDuration();

    std::string str;
    if (d.days) {
        auto day_str = localization->str(LSTR_DAYS);
        if (d.days <= 1) day_str = localization->str(LSTR_DAY_CAPITALIZED);

        str += fmt::format("{} {} ", d.days, day_str);
    }

    if (d.hours) {
        auto hour_str = localization->str(LSTR_HOURS);
        if (d.hours <= 1) hour_str = localization->str(LSTR_HOUR);

        str += fmt::format("{} {} ", d.hours, hour_str);
    }

    if (d.minutes && !d.days) {
        auto minute_str = localization->str(LSTR_MINUTES);
        if (d.minutes <= 1) minute_str = localization->str(LSTR_MINUTE);

        str += fmt::format("{} {} ", d.minutes, minute_str);
    }

    if (d.seconds && !d.hours && !d.days) {
        auto seconds_str = localization->str(LSTR_SECONDS);
        if (d.seconds <= 1) seconds_str = localization->str(LSTR_SECOND);

        str += fmt::format("{} {} ", d.seconds, seconds_str);
    }

    if (!str.empty() && str.back() == ' ')
        str.pop_back();

    return str;
}

//----- (0044CE08) --------------------------------------------------------
void GUIWindow::DrawText(GUIFont *font, Pointi position, Color color, std::string_view text, Recti frameRect, int maxY, Color shadowColor) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_GUIWINDOW_DRAWTEXT, std::string(text));
    font->DrawText(frameRect, position, color, text, maxY, shadowColor);
}

bool GUIWindow::Contains(unsigned int x, unsigned int y) {
    if (Gui *gui = this->gui(); gui && gui == Gui::active())
        return gui->root().geometry().contains(Pointi(x, y)); // The tree fills the interface.
    return frameRect.contains(Pointi(x, y));
}

void GUIWindow::InitializeGUI() {
    SetUserInterface(PartyAlignment::PartyAlignment_Neutral);
    MainMenuUI_LoadFontsAndSomeStuff();
}

GUIWindow::GUIWindow(WindowType windowType, Pointi position, Sizei dimensions, std::string_view hint): eWindowType(windowType) {
    this->mouse = EngineIocContainer::ResolveMouse();

    MM_TRACE("New window: {}", toString(windowType));
    lWindowList.push_front(this);
    frameRect = Recti(position.x, position.y, dimensions.w, dimensions.h);

    this->sHint = hint;
}

void DialogueEnding() {
    speakingNpcId = 0;
    pDialogueWindow = nullptr;
    animTimer->setPaused(false);
    gameTimer->setPaused(false);
}

void closeTargetedSpellWindow() {
    if (pGUIWindow_CastTargetedSpell) {
        if (current_screen_type == SCREEN_CHARACTERS) {
            mouse->SetCursorImage("MICON2");
        } else {
            pGUIWindow_CastTargetedSpell = nullptr;
            mouse->SetCursorImage("MICON1");
            engine->_statusBar->clearEvent();
            IsEnchantingInProgress = false;
            back_to_game();
        }
    }
}

void onEscape() {
    closeTargetedSpellWindow();

    pParty->switchToNextActiveCharacter(); // A shop could leave a character who can't act active.

    window_SpeakInHouse = nullptr;
    pGUIWindow_CurrentMenu = nullptr;
    pGUIWindow_CurrentChest = nullptr;

    gameTimer->setPaused(false);
    current_screen_type = SCREEN_GAME;
}

void GUI_UpdateWindows() {
    // should never activte this - gameui window should always be open
    if (lWindowList.size() < 1) assert(false);

    std::list<GUIWindow *> tmpWindowList(lWindowList);
    tmpWindowList.reverse();  // new windows are push front - but front should be drawn last?? testing
    for (GUIWindow *pWindow : tmpWindowList) {
        pWindow->Update();
        render->flush2D(); // Text is drawn after the quads, so the window's text goes out before the next window.
    }

    if (isHoldingMouseRightButton()) {
        std::shared_ptr<Io::Mouse> mouse = EngineIocContainer::ResolveMouse();
        UI_OnMouseRightClick(mouse->position());
    }
}

//----- (004226EF) --------------------------------------------------------
void SetUserInterface(PartyAlignment align) {
    // TODO(captainurist): function-local static, the applied alignment should live next to the UI skin it caches.
    static std::optional<PartyAlignment> intAlign;
    if (intAlign == align) return;
    intAlign = align;

    extern void set_default_ui_skin_colors();
    set_default_ui_skin_colors();

    if (!parchment)
        parchment = assets->getIcon("parchment");

    if (align == PartyAlignment::PartyAlignment_Evil) {
        game_ui_rightframe = assets->getIcon("ib-r-C.pcx");
        game_ui_bottomframe = assets->getIcon("ib-b-C.pcx");
        game_ui_topframe = assets->getIcon("ib-t-C.pcx");
        game_ui_leftframe = assets->getIcon("ib-l-C.pcx");
        game_ui_statusbar = assets->getIcon("IB-Foot-c.pcx");

        game_ui_right_panel_frame = assets->getIcon("ib-mb-C");
        game_ui_minimap_frame = assets->getIcon("ib-autmask-c");
        game_ui_minimap_compass = assets->getIcon("IB-COMP-C");

        game_ui_player_alert_green = assets->getIcon("IB-InitG-c");
        game_ui_player_alert_yellow = assets->getIcon("IB-InitY-c");
        game_ui_player_alert_red = assets->getIcon("IB-InitR-c");

        ui_btn_npc_left = assets->getIcon("IB-NPCLD-C");
        ui_btn_npc_right = assets->getIcon("IB-NPCRD-C");
        game_ui_btn_zoomin = assets->getIcon("ib-autout-C");
        game_ui_btn_zoomout = assets->getIcon("ib-autin-C");
        game_ui_player_selection_frame = assets->getIcon("IB-selec-C");
        game_ui_btn_cast = assets->getIcon("ib-m1d-c");
        game_ui_btn_rest = assets->getIcon("ib-m2d-c");
        game_ui_btn_quickref = assets->getIcon("ib-m3d-c");
        game_ui_btn_settings = assets->getIcon("ib-m4d-c");
        ui_exit_cancel_button_background = assets->getIcon("ib-bcu-c");

        game_ui_playerbuff_bless = assets->getIcon("isg-01-c");
        game_ui_playerbuff_preservation = assets->getIcon("isg-02-c");
        game_ui_playerbuff_hammerhands = assets->getIcon("isg-03-c");
        game_ui_playerbuff_pain_reflection = assets->getIcon("isg-04-c");

        game_ui_wizardEye = pIconsFrameTable->animationId("wizeyeC");
        game_ui_torchLight = pIconsFrameTable->animationId("torchC");

        game_ui_evtnpc = assets->getIcon("evtnpc-c");
        ui_character_inventory_background = assets->getIcon("fr_inven-c");

        messagebox_corner_y = assets->getIcon("cornr_ll-c");
        messagebox_corner_w = assets->getIcon("cornr_lr-c");
        messagebox_corner_x = assets->getIcon("cornr_ul-c");
        messagebox_corner_z = assets->getIcon("cornr_ur-c");
        messagebox_border_bottom = assets->getIcon("edge_btm-c");
        messagebox_border_left = assets->getIcon("edge_lf-c");
        messagebox_border_right = assets->getIcon("edge_rt-c");
        messagebox_border_top = assets->getIcon("edge_top-c");
        _591428_endcap = assets->getIcon("endcap-c");

        uGameUIFontMain = colorTable.MediumRed;
        uGameUIFontShadow = colorTable.Diesel;
    } else if (align == PartyAlignment::PartyAlignment_Neutral) {
        game_ui_rightframe = assets->getIcon("ib-r-A.pcx");
        game_ui_bottomframe = assets->getIcon("ib-b-A.pcx");
        game_ui_topframe = assets->getIcon("ib-t-A.pcx");
        game_ui_leftframe = assets->getIcon("ib-l-A.pcx");
        game_ui_statusbar = assets->getIcon("IB-Foot-a.pcx");

        game_ui_right_panel_frame = assets->getIcon("ib-mb-A");
        game_ui_minimap_frame = assets->getIcon("ib-autmask-a");
        game_ui_minimap_compass = assets->getIcon("IB-COMP-A");

        game_ui_player_alert_green = assets->getIcon("IB-InitG-a");
        game_ui_player_alert_yellow = assets->getIcon("IB-InitY-a");
        game_ui_player_alert_red = assets->getIcon("IB-InitR-a");

        ui_btn_npc_left = assets->getIcon("IB-NPCLD-A");
        ui_btn_npc_right = assets->getIcon("IB-NPCRD-A");
        game_ui_player_selection_frame = assets->getIcon("IB-selec-A");
        game_ui_btn_cast = assets->getIcon("ib-m1d-a");
        game_ui_btn_rest = assets->getIcon("ib-m2d-a");
        game_ui_btn_quickref = assets->getIcon("ib-m3d-a");
        game_ui_btn_settings = assets->getIcon("ib-m4d-a");
        game_ui_btn_zoomin = assets->getIcon("ib-autout-a");
        game_ui_btn_zoomout = assets->getIcon("ib-autin-a");
        ui_exit_cancel_button_background = assets->getIcon("ib-bcu-a");

        game_ui_playerbuff_bless = assets->getIcon("isg-01-a");
        game_ui_playerbuff_preservation = assets->getIcon("isg-02-a");
        game_ui_playerbuff_hammerhands = assets->getIcon("isg-03-a");
        game_ui_playerbuff_pain_reflection = assets->getIcon("isg-04-a");

        game_ui_wizardEye = pIconsFrameTable->animationId("wizeyeA");
        game_ui_torchLight = pIconsFrameTable->animationId("torchA");

        game_ui_evtnpc = assets->getIcon("evtnpc");
        ui_character_inventory_background = assets->getIcon("fr_inven");

        messagebox_corner_y = assets->getIcon("cornr_ll");
        messagebox_corner_w = assets->getIcon("cornr_lr");
        messagebox_corner_x = assets->getIcon("cornr_ul");
        messagebox_corner_z = assets->getIcon("cornr_ur");
        messagebox_border_bottom = assets->getIcon("edge_btm");
        messagebox_border_left = assets->getIcon("edge_lf");
        messagebox_border_right = assets->getIcon("edge_rt");
        messagebox_border_top = assets->getIcon("edge_top");
        _591428_endcap = assets->getIcon("endcap");

        uGameUIFontMain = colorTable.Diesel;
        uGameUIFontShadow = colorTable.StarkWhite;
    } else if (align == PartyAlignment::PartyAlignment_Good) {
        game_ui_rightframe = assets->getIcon("ib-r-B.pcx");
        game_ui_bottomframe = assets->getIcon("ib-b-B.pcx");
        game_ui_topframe = assets->getIcon("ib-t-B.pcx");
        game_ui_leftframe = assets->getIcon("ib-l-B.pcx");
        game_ui_statusbar = assets->getIcon("IB-Foot-b.pcx");

        game_ui_right_panel_frame = assets->getIcon("ib-mb-B");
        game_ui_minimap_frame = assets->getIcon("ib-autmask-b");
        game_ui_minimap_compass = assets->getIcon("IB-COMP-B");

        game_ui_player_alert_green = assets->getIcon("IB-InitG-b");
        game_ui_player_alert_yellow = assets->getIcon("IB-InitY-b");
        game_ui_player_alert_red = assets->getIcon("IB-InitR-b");

        ui_btn_npc_left = assets->getIcon("IB-NPCLD-B");
        ui_btn_npc_right = assets->getIcon("IB-NPCRD-B");
        game_ui_btn_zoomin = assets->getIcon("ib-autout-B");
        game_ui_btn_zoomout = assets->getIcon("ib-autin-B");
        game_ui_player_selection_frame = assets->getIcon("IB-selec-B");
        game_ui_btn_cast = assets->getIcon("ib-m1d-b");
        game_ui_btn_rest = assets->getIcon("ib-m2d-b");
        game_ui_btn_quickref = assets->getIcon("ib-m3d-b");
        game_ui_btn_settings = assets->getIcon("ib-m4d-b");
        ui_exit_cancel_button_background = assets->getIcon("ib-bcu-b");

        game_ui_playerbuff_bless = assets->getIcon("isg-01-b");
        game_ui_playerbuff_preservation = assets->getIcon("isg-02-b");
        game_ui_playerbuff_hammerhands = assets->getIcon("isg-03-b");
        game_ui_playerbuff_pain_reflection = assets->getIcon("isg-04-b");

        game_ui_wizardEye = pIconsFrameTable->animationId("wizeyeB");
        game_ui_torchLight = pIconsFrameTable->animationId("torchB");

        game_ui_evtnpc = assets->getIcon("evtnpc-b");
        ui_character_inventory_background = assets->getIcon("fr_inven-b");

        messagebox_corner_y = assets->getIcon("cornr_ll-b");
        messagebox_corner_w = assets->getIcon("cornr_lr-b");
        messagebox_corner_x = assets->getIcon("cornr_ul-b");
        messagebox_corner_z = assets->getIcon("cornr_ur-b");
        messagebox_border_bottom = assets->getIcon("edge_btm-b");
        messagebox_border_left = assets->getIcon("edge_lf-b");
        messagebox_border_right = assets->getIcon("edge_rt-b");
        messagebox_border_top = assets->getIcon("edge_top-b");
        _591428_endcap = assets->getIcon("endcap-b");

        uGameUIFontMain = colorTable.MediumBlue;
        uGameUIFontShadow = colorTable.White;
    } else {
        assert(false);
    }

    UI_Create();
}

bool isHoldingMouseRightButton() {
    return holdingMouseRightButton;
}

Color GetSkillColor(Class uPlayerClass, Skill uPlayerSkillType, Mastery skill_mastery) {
    if (skillMaxMasteryPerClass[uPlayerClass][uPlayerSkillType] >= skill_mastery)
        return ui_character_skillinfo_can_learn;
    for (Class promotionClass : promotionsForClass(uPlayerClass))
        if (skillMaxMasteryPerClass[promotionClass][uPlayerSkillType] >= skill_mastery)
            return ui_character_skillinfo_can_learn_gm;
    return ui_character_skillinfo_cant_learn;
}

std::string BuildDialogueString(std::string_view str, int uPlayerID, NPCData *npc, Item *item, HouseId houseId, ShopScreen shop_screen, Time *a6) {
    std::string v1;
    Character *pPlayer;       // ebx@3
    int v29;               // eax@68
    std::vector<AwardId> addressingBits;
    CivilTime time;
    std::string result;

    pPlayer = &pParty->pCharacters[uPlayerID];

    for (int i = 0, dst = 0; i < str.length(); ++i) {
        char c = str[i];  // skip through string till we find insertion point
        if (c != '%') {
            result += c;  // add char to result string
        } else {
            int mask = 10 * (int)(str[i + 1] - '0') + str[i + 2] - '0';  // mask tells what the gap needs filling with
            i += 2;

            switch (mask) {
            case 1:
                result += npc->name;
                break;
            case 2:
                result += pPlayer->name;
                i += 2;
                break;
            case 3:
            case 4:
                result += v1;
                break;
            case 5:
                time = pParty->GetPlayingTime().toCivilTime();
                if (time.hour >= 11 && time.hour < 20) {
                    result += localization->str(LSTR_DAY_LOWERCASE);
                } else if (time.hour >= 5 && time.hour < 11) {
                    result += localization->str(LSTR_MORNING);
                } else {
                    result += localization->str(LSTR_EVENING);
                }
                // TODO(captainurist): ^ and what about night?
                break;
            case 6:
                if (pPlayer->uSex == SEX_FEMALE) {
                    result += localization->str(LSTR_LADY_LOWERCASE);
                } else {
                    result += localization->str(LSTR_SIR_LOWERCASE);
                }
                break;
            case 7:
                if (pPlayer->uSex == SEX_FEMALE) {
                    result += localization->str(LSTR_LADY_CAPITALIZED);
                } else {
                    result += localization->str(LSTR_SIR_CAPITALIZED);
                }
                break;
            case 8:
                // #mm6 remnant, this code simply won't work in mm7, relevant bits don't look like they are related
                // to titles.
                assert(false);
                for (int bit : possibleAddressingAwardBits)
                    if (pPlayer->_achievedAwardsBits[static_cast<AwardId>(bit)])
                        addressingBits.push_back(static_cast<AwardId>(bit));
                if (!addressingBits.empty()) {
                    AwardId currentAddressingAwardBit = addressingBits[vrng->random(addressingBits.size())];
                    result += pAwards[currentAddressingAwardBit].pText;
                } else {
                    result += pNPCTopics[55].pText; // #mm6 remnant, in mm7 that's a dialogue text for Thieves to Rogues promotion.
                }
                break;
            case 9:
                if (npc->sex == SEX_FEMALE) {
                    result += localization->str(LSTR_HER);
                } else {
                    result += localization->str(LSTR_HIS);
                }
                break;
            case 10:
                if (pPlayer->uSex == SEX_FEMALE) {
                    result += localization->str(LSTR_LADY_CAPITALIZED);
                } else {
                    result += localization->str(LSTR_LORD);
                }
                break;
            case 11:
                result += GetReputationString(pParty->GetPartyReputation());
                break;
            case 12:
                result += GetReputationString(npc->rep);
                break;
            case 13:
                result += pNPCStats->sub_495366_MispronounceName(pPlayer->name[0], pPlayer->uSex);
                break;
            case 14:
                if (npc->sex == SEX_FEMALE) {
                    result += localization->str(LSTR_SISTER);
                } else {
                    result += localization->str(LSTR_BROTHER);
                }
                break;
            case 15:
                result += localization->str(LSTR_DAUGHTER);
                break;
            case 16:
                if (npc->sex == SEX_FEMALE) {
                    result += localization->str(LSTR_SISTER);
                } else {
                    result += localization->str(LSTR_BROTHER);
                }
                break;
            case 17:  // hired npc text
            {
                unsigned pay_percentage = pNPCStats->pProfessions[npc->profession].uHirePrice / 100;
                if (pay_percentage == 0) pay_percentage = 1;
                v1 = fmt::format("{}", pay_percentage);
                result += v1;
                break;
            }
            case 18:
            case 19:
            case 20:
            case 21:
            case 22:
            case 26:
                v1 = str.substr(i + 1, 2);
                if (v1.starts_with('0'))
                    v1 = v1.substr(1);
                result += v1;
                break;
            case 23:
                if (engine->_currentLoadedMapId != MAP_INVALID) {
                    result += pMapTable->pInfos[engine->_currentLoadedMapId].name;
                } else {
                    result += localization->str(LSTR_UNKNOWN);
                }
                break;

            case 24:  // item name
                v1 = fmt::format("{::}{}\f00000\n", colorTable.PaleCanary.tag(), item->GetDisplayName());
                result += v1;
                break;

            case 25:  // base prices
                switch (shop_screen) {
                case SHOP_SCREEN_INVALID:
                    assert(false);
                    [[fallthrough]];
                case SHOP_SCREEN_BUY:
                    v29 = PriceCalculator::baseItemBuyingPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_SCREEN_SELL:
                    v29 = PriceCalculator::baseItemSellingPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_SCREEN_IDENTIFY:
                    v29 = PriceCalculator::baseItemIdentifyPrice(houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_SCREEN_REPAIR:
                    v29 = PriceCalculator::baseItemRepairPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_SCREEN_SELL_FOR_CHEAP:
                    v29 = PriceCalculator::baseItemSellingPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier) / 2;
                    break;
                }
                v1 = fmt::format("{}", v29);
                result += v1;
                break;

            case 27:  // actual price
                v29 = PriceCalculator::itemBuyingPriceForPlayer(pPlayer, item->GetValue(), houseTable[houseId].fPriceMultiplier);
                if (shop_screen == SHOP_SCREEN_SELL) {
                    v29 = PriceCalculator::itemSellingPriceForPlayer(pPlayer, *item, houseTable[houseId].fPriceMultiplier);
                    v1 = fmt::format("{}", v29);
                    result += v1;
                    break;
                }
                if (shop_screen != SHOP_SCREEN_IDENTIFY) {
                    if (shop_screen == SHOP_SCREEN_REPAIR) {
                    v29 = PriceCalculator::itemRepairPriceForPlayer(
                        pPlayer, item->GetValue(),
                        houseTable[houseId].fPriceMultiplier);
                    } else if (shop_screen == SHOP_SCREEN_SELL_FOR_CHEAP) {
                        // TODO(captainurist): encapsulate this logic in PriceCalculator
                        v29 = PriceCalculator::itemSellingPriceForPlayer(pPlayer, *item, houseTable[houseId].fPriceMultiplier) / 2;
                        if (!v29)  // cannot be 0
                            v29 = 1;
                        v1 = fmt::format("{}", v29);
                        result += v1;
                        break;
                    }
                    v1 = fmt::format("{}", v29);
                    result += v1;
                    break;
                }
                v1 = fmt::format("{}", PriceCalculator::itemIdentificationPriceForPlayer(pPlayer, houseTable[houseId].fPriceMultiplier));
                result += v1;
                break;

            case 28:  // shop type - blacksmith ect..
                result += houseTable[houseId].pProprieterTitle;
                break;

            case 29:  // identify cost
                v1 = fmt::format("{}", PriceCalculator::itemIdentificationPriceForPlayer(pPlayer, houseTable[houseId].fPriceMultiplier));
                result += v1;
                break;
            case 30:
                if (!a6) {
                    // result += eventId;
                    assert(false); // should never get here?
                    break;
                }
                time = a6->toCivilTime();
                result += localization->format(LSTR_S_D_D, localization->monthName(time.month - 1), time.day, time.year);
                break;
            case 31:
            case 32:
            case 33:
            case 34:
                result += pParty->pCharacters[mask - 31].name;
                break;
            default:
                if (mask <= 50 || mask > 70) {
                    v1 = str.substr(i + 1, 2);
                    if (v1.starts_with('0'))
                        v1 = v1.substr(1);
                    result += v1;
                    break;
                }
                if (mask - 51 >= 20) {
                    // result += eventId;
                    assert(false); // should never get here?
                    break;
                }

                time = pParty->PartyTimes._s_times[mask - 51].toCivilTime();
                result += localization->format(LSTR_S_D_D, localization->monthName(time.month - 1), time.day, time.year);
                break;
            }
        }
    }

    return result;
}

WindowManager windowManager;

void WindowManager::DeleteAllVisibleWindows() {
    pDialogueWindow = nullptr;
    pGUIWindow_ScrollWindow = nullptr;
    pGUIWindow_CastTargetedSpell = nullptr;
    pGameOverWindow = nullptr;
    pGUIWindow_BranchlessDialogue = nullptr;
    window_SpeakInHouse = nullptr;
    pGUIWindow_CurrentChest = nullptr;
    pGUIWindow_CurrentMenu = nullptr;

    // Only primary window should be left now
    assert(lWindowList.size() == 1 && "Leaking GUIWindows");

    // reset screen state after deleting all windows
    current_screen_type = SCREEN_GAME;
    deferredCalls().clearAllInput();

    // TODO(captainurist): Unload() un-pauses the game timer, which is not always the right thing to do.
    //                     So we hack. Find a better way.
    bool wasPaused = gameTimer->isPaused();
    pMediaPlayer->Unload();
    gameTimer->setPaused(wasPaused);
}

void MainMenuUI_LoadFontsAndSomeStuff() {
    // for (unsigned i = 0; i < 480; ++i) {  // must be 480 - needs sorting
    //     pSRZBufferLineOffsets[i] = 640 * i;  // must be 640 - needs sorting
    // }
    if (!assets->pFontArrus)
        assets->pFontArrus = GUIFont::LoadFont("arrus.fnt");
    if (!assets->pFontLucida)
        assets->pFontLucida = GUIFont::LoadFont("lucida.fnt");
    if (!assets->pFontCreate)
        assets->pFontCreate = GUIFont::LoadFont("create.fnt");
    if (!assets->pFontSmallnum)
        assets->pFontSmallnum = GUIFont::LoadFont("smallnum.fnt");
    if (!assets->pFontComic)
        assets->pFontComic = GUIFont::LoadFont("comic.fnt");
}

static void LoadPartyBuffIcons() {
    for (unsigned i = 0; i < 14; ++i)
        party_buff_icons[i] = assets->getImage_Buff(fmt::format("isn-{:02}", i + 1));

    uIconIdx_FlySpell = pIconsFrameTable->animationId("spell21");
    uIconIdx_WaterWalk = pIconsFrameTable->animationId("spell27");
}

void UI_Create() {
    game_ui_minimap_dirs[0] = assets->getIcon("MAPDIR1");
    game_ui_minimap_dirs[1] = assets->getIcon("MAPDIR2");
    game_ui_minimap_dirs[2] = assets->getIcon("MAPDIR3");
    game_ui_minimap_dirs[3] = assets->getIcon("MAPDIR4");
    game_ui_minimap_dirs[4] = assets->getIcon("MAPDIR5");
    game_ui_minimap_dirs[5] = assets->getIcon("MAPDIR6");
    game_ui_minimap_dirs[6] = assets->getIcon("MAPDIR7");
    game_ui_minimap_dirs[7] = assets->getIcon("MAPDIR8");

    game_ui_bar_blue = assets->getIcon("ib-statB");
    game_ui_bar_green = assets->getIcon("ib-statG");
    game_ui_bar_yellow = assets->getIcon("ib-statY");
    game_ui_bar_red = assets->getIcon("ib-statR");
    game_ui_monster_hp_background = assets->getIcon("mhp_bg");
    game_ui_monster_hp_border_left = assets->getIcon("mhp_capl");
    game_ui_monster_hp_border_right = assets->getIcon("mhp_capr");
    game_ui_monster_hp_green = assets->getIcon("mhp_grn");
    game_ui_monster_hp_red = assets->getIcon("mhp_red");
    game_ui_monster_hp_yellow = assets->getIcon("mhp_yel");
    ui_leather_mm7 = assets->getIcon("LEATHER");
    ui_leather_mm6 = assets->getIcon("ibground");
    dialogue_ui_x_x_u = assets->getIcon("x_x_u");
    ui_buttdesc2 = assets->getIcon("BUTTESC2");
    dialogue_ui_x_ok_u = assets->getIcon("x_ok_u");
    ui_buttyes2 = assets->getIcon("BUTTYES2");

    auto primaryWindow = std::make_unique<GUIWindow_GameUi>();
    primaryWindow->setVisible(pPrimaryWindow && pPrimaryWindow->isVisible()); // A game that runs keeps its screen.
    GUIWindow_GameUi *gameUi = primaryWindow.get();
    pPrimaryWindow = std::move(primaryWindow);
    game_ui_tome_quests = assets->getIcon("ib-td1-A");
    game_ui_tome_autonotes = assets->getIcon("ib-td2-A");
    game_ui_tome_maps = assets->getIcon("ib-td3-A");
    game_ui_tome_calendar = assets->getIcon("ib-td4-A");
    game_ui_tome_storyline = assets->getIcon("ib-td5-A");

    bFlashAutonotesBook = false;
    bFlashQuestBook = false;
    bFlashHistoryBook = false;

    LoadPartyBuffIcons();
    gameUi->createGui();
}

GUIWindow *activeWindow(const Gui *gui) {
    auto active = std::ranges::find_if(lWindowList, [gui](GUIWindow *window) {
        Gui *windowGui = window->gui();
        return window->isVisible() && windowGui && (!gui || windowGui == gui);
    });
    return active == lWindowList.end() ? nullptr : *active;
}
