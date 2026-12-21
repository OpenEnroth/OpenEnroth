#include "UICharacter.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Data/AwardEnumFunctions.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Timer.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Data/AwardEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Button.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIInventory.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/GUIFont.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

Color ui_mainmenu_copyright_color;

Color ui_character_tooltip_header_default_color;
Color ui_character_default_text_color;
Color ui_character_skill_highlight_color;
Color ui_character_header_text_color;
Color ui_character_bonus_text_color;
Color ui_character_bonus_text_color_neg;
Color ui_character_skill_upgradeable_color;
Color ui_character_skill_default_color;
Color ui_character_stat_default_color;
Color ui_character_stat_buffed_color;
Color ui_character_stat_debuffed_color;
Color ui_character_skillinfo_can_learn;
Color ui_character_skillinfo_can_learn_gm;
Color ui_character_skillinfo_cant_learn;
Color ui_character_condition_normal_color;
Color ui_character_condition_light_color;
Color ui_character_condition_moderate_color;
Color ui_character_condition_severe_color;
std::array<Color, 6> ui_character_award_color;

Color ui_game_minimap_outline_color;
Color ui_game_minimap_actor_friendly_color;
Color ui_game_minimap_actor_hostile_color;
Color ui_game_minimap_actor_corpse_color;
Color ui_game_minimap_decoration_color_1;
Color ui_game_minimap_projectile_color;
Color ui_game_minimap_treasure_color;

Color ui_gamemenu_video_gamma_title_color;
Color ui_gamemenu_keys_action_name_color;
Color ui_gamemenu_keys_key_selection_blink_color_1;
Color ui_gamemenu_keys_key_selection_blink_color_2;
Color ui_gamemenu_keys_key_default_color;

Color ui_book_quests_title_color;
Color ui_book_quests_text_color;
Color ui_book_autonotes_title_color;
Color ui_book_autonotes_text_color;
Color ui_book_map_title_color;
Color ui_book_map_coordinates_color;

Color ui_book_calendar_title_color;
Color ui_book_calendar_time_color;
Color ui_book_calendar_day_color;
Color ui_book_calendar_month_color;
Color ui_book_calendar_year_color;
Color ui_book_calendar_moon_color;
Color ui_book_calendar_location_color;

Color ui_book_journal_title_color;
Color ui_book_journal_text_color;
Color ui_book_journal_text_shadow;

Color ui_game_dialogue_npc_name_color;
Color ui_game_dialogue_option_highlight_color;
Color ui_game_dialogue_option_normal_color;

Color ui_house_player_cant_interact_color;

void set_default_ui_skin_colors() {
    ui_mainmenu_copyright_color = colorTable.White;

    ui_character_tooltip_header_default_color = colorTable.PaleCanary;
    ui_character_default_text_color = colorTable.White;
    ui_character_header_text_color = colorTable.PaleCanary;
    ui_character_bonus_text_color = colorTable.Green;
    ui_character_bonus_text_color_neg = colorTable.Red;

    ui_character_skill_upgradeable_color = colorTable.BoltBlue;
    ui_character_skill_default_color = colorTable.Red;
    ui_character_skill_highlight_color = colorTable.Red;

    ui_character_stat_default_color = colorTable.White;
    ui_character_stat_buffed_color = colorTable.Green;
    ui_character_stat_debuffed_color = colorTable.Scarlet;

    ui_character_skillinfo_can_learn = colorTable.White;
    ui_character_skillinfo_can_learn_gm = colorTable.Yellow;
    ui_character_skillinfo_cant_learn = colorTable.Red;

    ui_character_condition_normal_color = colorTable.White;
    ui_character_condition_light_color = colorTable.Green;
    ui_character_condition_moderate_color = colorTable.Sunflower;
    ui_character_condition_severe_color = colorTable.Scarlet;

    ui_character_award_color[0] = colorTable.Magenta;
    ui_character_award_color[1] = colorTable.Malibu;
    ui_character_award_color[2] = colorTable.MoonRaker;
    ui_character_award_color[3] = colorTable.ScreaminGreen;
    ui_character_award_color[4] = colorTable.Canary;
    ui_character_award_color[5] = colorTable.Mimosa;

    ui_game_minimap_outline_color = colorTable.Blue;
    ui_game_minimap_actor_friendly_color = colorTable.Green;
    ui_game_minimap_actor_hostile_color = colorTable.Red;
    ui_game_minimap_actor_corpse_color = colorTable.Yellow;
    ui_game_minimap_decoration_color_1 = colorTable.White;
    ui_game_minimap_projectile_color = colorTable.Red;
    ui_game_minimap_treasure_color = colorTable.Blue;

    ui_gamemenu_video_gamma_title_color = colorTable.PaleCanary;
    ui_gamemenu_keys_action_name_color = colorTable.White;
    ui_gamemenu_keys_key_selection_blink_color_1 = colorTable.Temptress;
    ui_gamemenu_keys_key_selection_blink_color_2 = colorTable.Sunflower;
    ui_gamemenu_keys_key_default_color = colorTable.White;

    ui_book_quests_title_color = colorTable.White;
    ui_book_quests_text_color = colorTable.White;
    ui_book_autonotes_title_color = colorTable.White;
    ui_book_autonotes_text_color = colorTable.White;
    ui_book_map_title_color = colorTable.White;
    ui_book_map_coordinates_color = colorTable.White;

    ui_book_calendar_title_color = colorTable.White;
    ui_book_calendar_time_color = colorTable.Tundora;
    ui_book_calendar_day_color = colorTable.Tundora;
    ui_book_calendar_month_color = colorTable.Tundora;
    ui_book_calendar_year_color = colorTable.Tundora;
    ui_book_calendar_moon_color = colorTable.Tundora;
    ui_book_calendar_location_color = colorTable.Tundora;

    ui_book_journal_title_color = colorTable.White;
    ui_book_journal_text_color = colorTable.White;
    ui_book_journal_text_shadow = colorTable.Black;

    ui_game_dialogue_npc_name_color = colorTable.EasternBlue;
    ui_game_dialogue_option_highlight_color = colorTable.Sunflower;
    ui_game_dialogue_option_normal_color = colorTable.White;

    ui_house_player_cant_interact_color = colorTable.PaleCanary;
}

std::shared_ptr<GraphicsImage> ui_character_skills_background;
std::shared_ptr<GraphicsImage> ui_character_awards_background;
std::shared_ptr<GraphicsImage> ui_character_stats_background;
std::shared_ptr<GraphicsImage> ui_character_inventory_background;

static constexpr Recti PAGE_HEADER_BOX(12, 9, 436, 18);
static constexpr Recti STATS_ATTRIBUTES_BOX(12, 38, 232, 136);
static constexpr Recti STATS_VITALS_BOX(12, 182, 232, 63);
static constexpr Recti STATS_CONDITION_BOX(12, 252, 232, 50);
static constexpr Recti STATS_LEVEL_BOX(255, 39, 193, 61);
static constexpr Recti STATS_COMBAT_BOX(255, 109, 193, 81);
static constexpr Recti STATS_RESISTANCES_BOX(255, 199, 193, 103);
static constexpr Recti SKILLS_LEFT_BOX(12, 38, 211, 264);
static constexpr Recti SKILLS_RIGHT_BOX(235, 38, 213, 264);
static constexpr Recti AWARDS_BOX(11, 39, 410, 263);
static constexpr int TEXT_INSET = 6; // From the left and right edges of a box to its text.
static constexpr int COMBAT_SPACING = 16; // Between the combat names and their values.
static constexpr int AWARD_SPACING = 8; // Between two awards.

static WindowType reopenPage = WINDOW_CHARACTER_STATS; // The page the next character screen opens on.

static void leaveShopInventory() {
    back_to_game();
    engine->_messageQueue->clear();
    PlayButtonClickSound();
    pGUIWindow_CurrentMenu = nullptr;
    current_screen_type = SCREEN_HOUSE;
}

static void closeCharacterScreen() {
    back_to_game();
    engine->_messageQueue->clear();
    onEscape();
}

static void setUpLabel(Label &label, GUIFont *font, LabelAlignment alignment, Sizei size) {
    label.setFont(font);
    label.setAlignment(alignment);
    label.setFixedWidth(size.w);
    label.setFixedHeight(size.h);
}

GUIWindow_CharacterRecord::GUIWindow_CharacterRecord(ScreenType screen, std::optional<WindowType> page) :
    GameScreenOverlay(WINDOW_CHARACTER_RECORD, CHARACTERS_ACTIVE), _screen(screen) {
    gameTimer->setPaused(true);
    CharacterUI_LoadPaperdollTextures();
    current_screen_type = screen;
    ui_character_skills_background = assets->getIcon("fr_skill");
    ui_character_awards_background = assets->getIcon("fr_award");
    ui_character_stats_background = assets->getIcon("fr_stats");

    viewArea().addChild(&_around, 0, 0);

    view().setSize({460, 344});

    setUpStatsPage();
    setUpSkillsPage();
    setUpAwardsPage();

    _inventory.setId("CharacterScreen_InventoryGrid");
    _inventory.setSize({460, 344});
    _inventory.setGridOrigin({6, 9});
    _inventory.setLook(INVENTORY_GRID_MARKED);
    view().addChild(&_inventory, {0, 0});

    struct Tab {
        Button *button;
        WindowType page; // `WINDOW_NULL` for the exit.
        std::string_view id;
        int x;
        InputAction action;
        LstrId hint;
        std::string_view pressedImage;
    };
    for (const Tab &tab : {Tab{&_statsTab, WINDOW_CHARACTER_STATS, "CharacterScreen_Stats", 12, INPUT_ACTION_OPEN_STATS, LSTR_STATS, "ib-cd1-d"},
                           Tab{&_skillsTab, WINDOW_CHARACTER_SKILLS, "CharacterScreen_Skills", 102, INPUT_ACTION_OPEN_SKILLS, LSTR_SKILLS, "ib-cd2-d"},
                           Tab{&_inventoryTab, WINDOW_CHARACTER_INVENTORY, "CharacterScreen_Inventory", 192, INPUT_ACTION_OPEN_INVENTORY, LSTR_INVENTORY,
                               "ib-cd3-d"},
                           Tab{&_awardsTab, WINDOW_CHARACTER_AWARDS, "CharacterScreen_Awards", 282, INPUT_ACTION_OPEN_AWARDS, LSTR_AWARDS, "ib-cd4-d"},
                           Tab{&_exit, WINDOW_NULL, "CharacterScreen_Exit", 371, INPUT_ACTION_INVALID, LSTR_EXIT_DIALOGUE, "ib-cd5-d"}}) {
        tab.button->setId(std::string(tab.id));
        tab.button->setAction(tab.action);
        tab.button->setHint(localization->str(tab.hint));
        tab.button->setPressedImage(assets->getIcon(tab.pressedImage));
        if (tab.page != WINDOW_NULL) {
            tab.button->setCheckedImage(assets->getIcon(tab.pressedImage)); // A page tab shows pressed while its page is open.
            tab.button->setPressMode(BUTTON_PRESS_IF_ACCEPTED); // `showPage()` shows it pressed.
            tab.button->clicked().connect(this, [this, page = tab.page] { showPage(page); });
        }
        view().addChild(tab.button, {tab.x, 308});
        addWidgetButton(tab.button);
    }
    _exit.clicked().connect(this, [this] { escape(); });
    _exit.setPressMode(BUTTON_PRESS_AFTER_SHOWN);
    for (Button *button : std::initializer_list<Button *>{&_around, &_inventory}) {
        addWidgetButton(button);
        button->clicked().connect(this, [this] {
            if (_page == WINDOW_CHARACTER_INVENTORY) // The stats page takes the clicks around it too, and does nothing with them.
                pParty->activeCharacter().OnInventoryLeftClick(_inventory.mousePoint());
        });
    }

    CanvasPanel &dollWindow = columnWindow(); // Each call puts its panel on the screen, the window one goes first.
    _paperdoll.addTo(dollWindow, columnTop(), "CharacterScreen_Paperdoll");
    _detail.setId("CharacterScreen_Detail");
    _detail.clicked().connect(this, [this] { toggleRingView(); });
    _detail.setHint(localization->str(LSTR_DETAIL_TOGGLE));
    placeDetailButton();
    columnBottom();
    _paperdoll.leftClicked().connect(this, OnPaperdollLeftClick); // Can destroy this window.
    addWidgetButton(&_paperdoll.clickArea());
    addWidgetButton(&_detail);

    setPage(page.value_or(reopenPage));
    fillAwardsData();
}

GUIWindow_CharacterRecord::~GUIWindow_CharacterRecord() = default;

Paperdoll *shownPaperdoll() {
    if (current_screen_type == SCREEN_CASTING)
        return &static_cast<GUIWindow_Inventory_CastSpell *>(pGUIWindow_CastTargetedSpell.get())->paperdoll();
    if (pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType == WINDOW_CHARACTER_RECORD)
        return &characterRecord()->paperdoll();
    return nullptr;
}

GUIWindow_CharacterRecord *characterRecord() {
    assert(pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType == WINDOW_CHARACTER_RECORD);
    return static_cast<GUIWindow_CharacterRecord *>(pGUIWindow_CurrentMenu.get());
}

void setCharacterScreenPage(WindowType page) {
    reopenPage = page;
}

void openInventory() {
    if (current_screen_type != SCREEN_GAME)
        return; // Another key of the same frame opened a screen, like a quick spell's item window.
    if (pParty->hasActiveCharacter()) {
        pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_CharacterRecord>(SCREEN_CHARACTERS);
        characterRecord()->showPage(WINDOW_CHARACTER_INVENTORY);
    }
}

void GUIWindow_CharacterRecord::setUpStatsPage() {
    _statsPage.setSize({460, 344});
    view().addChild(&_statsPage, {0, 0});
    GUIFont *font = assets->pFontArrus.get();
    int pitch = font->GetHeight() - 2;

    Sizei headerSize(PAGE_HEADER_BOX.w - 2 * TEXT_INSET, PAGE_HEADER_BOX.h);
    Pointi headerPosition(PAGE_HEADER_BOX.x + TEXT_INSET, PAGE_HEADER_BOX.y);
    setUpLabel(_statsTitle, font, LABEL_ALIGN_LEFT, headerSize);
    setUpLabel(_statsSkillPoints, font, LABEL_ALIGN_RIGHT, headerSize);
    _statsPage.addChild(&_statsTitle, headerPosition);
    _statsPage.addChild(&_statsSkillPoints, headerPosition);

    // Each box is a grid of rows on the font's pitch, centered between two rows that stretch. The values, the slashes
    // and the maximums are in columns as wide as their widest text, so that the slashes line up.
    auto setUpGrid = [&](GridPanel &grid, const Recti &box, int rows) {
        grid.layoutBox().setMargins({TEXT_INSET, 0, TEXT_INSET, 0});
        grid.grid().setRow(0, {.stretch = 1});
        grid.grid().setRow(rows + 1, {.stretch = 1});
        _statsPage.addChild(&grid, box);
    };
    auto setUpRows = [&](GridPanel &grid, const Recti &box, std::span<StatRow> rows) {
        setUpGrid(grid, box, rows.size());
        grid.grid().setColumn(0, {.stretch = 1});
        for (int i = 0; i < rows.size(); i++) {
            StatRow &row = rows[i];
            for (Label *label : {&row.name, &row.value, &row.slash, &row.maximum, &row.wide}) {
                label->setFont(font);
                label->setFixedHeight(pitch);
            }
            row.value.setAlignment(LABEL_ALIGN_RIGHT);
            row.wide.setAlignment(LABEL_ALIGN_RIGHT);
            grid.addChild(&row.name, i + 1, 0);
            grid.addChild(&row.value, i + 1, 1);
            grid.addChild(&row.slash, i + 1, 2);
            grid.addChild(&row.maximum, i + 1, 3);
            grid.addChild(&row.wide, i + 1, 0, 1, 4);
        }
    };
    setUpRows(_attributesGrid, STATS_ATTRIBUTES_BOX, _attributes);
    setUpRows(_vitalsGrid, STATS_VITALS_BOX, _vitals);
    setUpRows(_levelGrid, STATS_LEVEL_BOX, _level);
    setUpRows(_resistancesGrid, STATS_RESISTANCES_BOX, _resistances);

    // The combat values aren't pairs, they start after the longest name.
    setUpGrid(_combatGrid, STATS_COMBAT_BOX, _combat.size());
    _combatGrid.grid().setColumn(1, {.stretch = 1});
    _combatGrid.grid().setColumnSpacing(COMBAT_SPACING);
    for (int i = 0; i < _combat.size(); i++) {
        for (Label *label : {&_combat[i].name, &_combat[i].value}) {
            label->setFont(font);
            label->setFixedHeight(pitch);
        }
        _combatGrid.addChild(&_combat[i].name, i + 1, 0);
        _combatGrid.addChild(&_combat[i].value, i + 1, 1);
    }

    setUpGrid(_conditionGrid, STATS_CONDITION_BOX, 2);
    for (Label *label : {&_condition, &_quickSpell}) {
        setUpLabel(*label, font, LABEL_ALIGN_LEFT, {STATS_CONDITION_BOX.w - 2 * TEXT_INSET, pitch});
        label->setTruncated(true);
    }
    _conditionGrid.addChild(&_condition, 1, 0);
    _conditionGrid.addChild(&_quickSpell, 2, 0);
}

void GUIWindow_CharacterRecord::setUpSkillsPage() {
    _skillsPage.setSize({460, 344});
    view().addChild(&_skillsPage, {0, 0});
    GUIFont *font = assets->pFontArrus.get();

    Sizei headerSize(PAGE_HEADER_BOX.w - 2 * TEXT_INSET, PAGE_HEADER_BOX.h);
    Pointi headerPosition(PAGE_HEADER_BOX.x + TEXT_INSET, PAGE_HEADER_BOX.y);
    setUpLabel(_skillsTitle, font, LABEL_ALIGN_LEFT, headerSize);
    setUpLabel(_skillsSkillPoints, font, LABEL_ALIGN_RIGHT, headerSize);
    _skillsPage.addChild(&_skillsTitle, headerPosition);
    _skillsPage.addChild(&_skillsSkillPoints, headerPosition);

    std::array<LstrId, 4> groupNames = {LSTR_WEAPONS, LSTR_MAGIC, LSTR_ARMOR, LSTR_MISC};
    for (int i = 0; i < 4; i++) {
        const Recti &box = i < 2 ? SKILLS_LEFT_BOX : SKILLS_RIGHT_BOX;
        Sizei size(box.w - 2 * TEXT_INSET, font->GetHeight());
        setUpLabel(_skillGroupNames[i], font, LABEL_ALIGN_LEFT, size);
        setUpLabel(_skillGroupLevels[i], font, LABEL_ALIGN_RIGHT, size);
        setUpLabel(_noSkills[i], assets->pFontLucida.get(), LABEL_ALIGN_LEFT, {size.w, assets->pFontLucida->GetHeight()});
        _skillGroupNames[i].setColor(ui_character_header_text_color);
        _skillGroupLevels[i].setColor(ui_character_header_text_color);
        _skillGroupNames[i].setText(std::string(localization->str(groupNames[i])));
        _skillGroupLevels[i].setText(std::string(localization->str(LSTR_LEVEL)));
        _noSkills[i].setText(std::string(localization->str(LSTR_NONE)));
        for (Label *label : {&_skillGroupNames[i], &_skillGroupLevels[i], &_noSkills[i]})
            _skillsPage.addChild(label, {box.x + TEXT_INSET, box.y}); // Moved to their rows with the skills.
    }
}

void GUIWindow_CharacterRecord::setUpAwardsPage() {
    _awardsPage.setSize({460, 344});
    view().addChild(&_awardsPage, {0, 0});
    setUpLabel(_awardsTitle, assets->pFontArrus.get(), LABEL_ALIGN_LEFT, {PAGE_HEADER_BOX.w - 2 * TEXT_INSET, PAGE_HEADER_BOX.h});
    _awardsPage.addChild(&_awardsTitle, {PAGE_HEADER_BOX.x + TEXT_INSET, PAGE_HEADER_BOX.y});

    // The arrows win the rows they share with the scroll bar.
    _awardsScroll.setId("CharacterScreen_AwardsScroll");
    _awardsScroll.setSize({16, 232});
    _awardsScroll.setThumb(assets->getIcon("con_x"), {-1, 3}, 211);
    _awardsPage.addChild(&_awardsScroll, {432, 54});
    _awardsPage.setWheelTarget(&_awardsScroll);
    _awardsScroll.paged().connect(this, [] { pAudioPlayer->playUISound(SOUND_StartMainChoice02); });
    _awardsUp.setId("CharacterScreen_AwardsUp");
    _awardsUp.clicked().connect(this, [this] { scrollAwards(-1); });
    _awardsUp.setSize(assets->getIcon("ar_up_up")->size());
    _awardsUp.setPressedImage(assets->getIcon("ar_up_dn"));
    _awardsPage.addChild(&_awardsUp, {430, 38});
    _awardsDown.setId("CharacterScreen_AwardsDown");
    _awardsDown.clicked().connect(this, [this] { scrollAwards(1); });
    _awardsDown.setSize(assets->getIcon("ar_dn_up")->size());
    _awardsDown.setPressedImage(assets->getIcon("ar_dn_dn"));
    _awardsPage.addChild(&_awardsDown, {430, 284});
    for (Button *button : std::initializer_list<Button *>{&_awardsUp, &_awardsDown, &_awardsScroll})
        addWidgetButton(button);
}

void GUIWindow_CharacterRecord::placeDetailButton() {
    if (_detail.parent())
        _detail.parent()->removeChild(&_detail);
    if (_paperdoll.isRingViewShown()) {
        _detail.setImage(ui_exit_cancel_button_background); // The Close bar of the ring view.
        _detail.setSize(ui_exit_cancel_button_background->size());
        columnBottom().addChild(&_detail, {3, 93}); // Over the four buttons of the right column, at (471, 445) in vanilla coordinates.
    } else {
        _detail.setImage(nullptr);
        _detail.setSize({30, 30});
        columnTop().addChild(&_detail, {132, 300});
    }
}

void GUIWindow_CharacterRecord::setPage(WindowType page) {
    _page = page;
    reopenPage = page;

    // The stats and inventory pages take the clicks around the page, the others have buttons there.
    _around.setEnabled(page == WINDOW_CHARACTER_STATS || page == WINDOW_CHARACTER_INVENTORY);
    _inventory.setVisible(page == WINDOW_CHARACTER_INVENTORY);
    _statsPage.setVisible(page == WINDOW_CHARACTER_STATS);
    _skillsPage.setVisible(page == WINDOW_CHARACTER_SKILLS);
    _awardsPage.setVisible(page == WINDOW_CHARACTER_AWARDS);
    _statsTab.setChecked(page == WINDOW_CHARACTER_STATS);
    _skillsTab.setChecked(page == WINDOW_CHARACTER_SKILLS);
    _inventoryTab.setChecked(page == WINDOW_CHARACTER_INVENTORY);
    _awardsTab.setChecked(page == WINDOW_CHARACTER_AWARDS);
}

Button &GUIWindow_CharacterRecord::pageTab(WindowType page) {
    switch (page) {
    case WINDOW_CHARACTER_STATS:
        return _statsTab;
    case WINDOW_CHARACTER_SKILLS:
        return _skillsTab;
    case WINDOW_CHARACTER_INVENTORY:
        return _inventoryTab;
    default:
        assert(page == WINDOW_CHARACTER_AWARDS);
        return _awardsTab;
    }
}

void GUIWindow_CharacterRecord::Update() {
    if (!pParty->hasActiveCharacter())
        return;
    Character *player = &pParty->activeCharacter();

    switch (_page) {
    case WINDOW_CHARACTER_STATS:
        view().setBackground(ui_character_stats_background);
        updateStatsPage(*player);
        break;
    case WINDOW_CHARACTER_SKILLS:
        view().setBackground(ui_character_skills_background);
        updateSkillsPage(*player);
        break;
    case WINDOW_CHARACTER_AWARDS:
        view().setBackground(ui_character_awards_background);
        updateAwardsPage();
        break;
    case WINDOW_CHARACTER_INVENTORY:
        view().setBackground(ui_character_inventory_background);
        _inventory.setInventory(&player->inventory);
        break;
    default:
        assert(false);
        break;
    }
    if (_page != WINDOW_CHARACTER_SKILLS)
        releaseSkillRows();

    _paperdoll.setCharacter(player);

    GameScreenOverlay::Update();
}

void GUIWindow_CharacterRecord::escape() {
    if (_screen == SCREEN_SHOP_INVENTORY) {
        leaveShopInventory(); // Destroys this window.
    } else {
        closeCharacterScreen(); // Destroys this window.
    }
}

void GUIWindow_CharacterRecord::showPage(WindowType page) {
    setPage(page);
    pageTab(page).showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (page == WINDOW_CHARACTER_AWARDS)
        fillAwardsData();
}

void GUIWindow_CharacterRecord::toggleRingView() {
    _paperdoll.setRingViewShown(!_paperdoll.isRingViewShown());
    placeDetailButton();
}

std::unique_ptr<TargetedSpellUI> CastSpellInfo::GetCastSpellInInventoryWindow() {
    gameTimer->setPaused(true);
    CharacterUI_LoadPaperdollTextures();
    return std::make_unique<GUIWindow_Inventory_CastSpell>(this);
}

std::string GUIWindow_CharacterRecord::getAchievedAwardsString(int idx) {
    std::string str;

    // TODO(captainurist): fmt can throw
    switch (_achievedAwardsList[idx]) {
    case AWARD_ARENA_PAGE_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_PAGE]);
        break;
    case AWARD_ARENA_SQUIRE_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_SQUIRE]);
        break;
    case AWARD_ARENA_KNIGHT_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_KNIGHT]);
        break;
    case AWARD_ARENA_LORD_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArenaWins[ARENA_LEVEL_LORD]);
        break;
    case AWARD_ARCOMAGE_WINS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArcomageWins);
        break;
    case AWARD_ARCOMAGE_LOSES:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumArcomageLoses);
        break;
    case AWARD_DEATHS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumDeaths);
        break;
    case AWARD_BOUNTIES_COLLECTED:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumBountiesCollected);
        break;
    case AWARD_FINE:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uFine);
        break;
    case AWARD_PRISON_TERMS:
        str = fmt::sprintf(pAwards[_achievedAwardsList[idx]].pText, pParty->uNumPrisonTerms);
        break;
    default:
        break;
    }

    if (str.empty())
        str = std::string(pAwards[_achievedAwardsList[idx]].pText);

    return str;
}

void GUIWindow_CharacterRecord::scrollAwards(int step) {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    _awardsScroll.stepBy(step);
}

//----- (0041A2C1) --------------------------------------------------------
int GetSizeInInventorySlots(int uNumPixels) {
    if (uNumPixels < 14)
        uNumPixels = 14;

    return ((uNumPixels - 14) >> 5) + 1;
}

static std::string skillUpHint(Skill skill) {
    const Character &character = pParty->activeCharacter();
    int level = character.getSkillValue(skill).level();
    int requiredSkillPoints = level + 1;
    if (skills_max_level[skill] <= level)
        return std::string(localization->str(LSTR_YOU_HAVE_ALREADY_MASTERED_THIS_SKILL));
    if (character.uSkillPoints < requiredSkillPoints)
        return localization->format(LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, requiredSkillPoints - character.uSkillPoints);
    return localization->format(LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, requiredSkillPoints);
}

static void raiseSkill(Skill skill) {
    Character *character = &pParty->activeCharacter();
    CombinedSkillValue skillValue = character->getSkillValue(skill);
    int cost = skillValue.level() + 1;

    if (character->uSkillPoints < cost) {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_SKILL_POINTS);
    } else if (skillValue.level() < skills_max_level[skill]) {
        character->setSkillValue(skill, CombinedSkillValue::increaseLevel(skillValue));
        character->uSkillPoints -= cost;
        character->playReaction(SPEECH_SKILL_INCREASE);
        pAudioPlayer->playUISound(SOUND_quest);
    } else {
        engine->_statusBar->setEvent(LSTR_YOU_HAVE_ALREADY_MASTERED_THIS_SKILL);
    }
}

void GUIWindow_CharacterRecord::createSkillRows() {
    releaseSkillRows();
    _skillsCharacterId = pParty->activeCharacterIndex();
    const Character &character = pParty->activeCharacter();

    GUIFont *font = assets->pFontLucida.get();
    int pitch = font->GetHeight() - 3;

    // A group's header, then a row for each skill the character has, or "None", on vanilla's rows. The second group
    // of a column starts where vanilla's does under the first one's last row.
    auto placeGroup = [&](int group, const Recti &box, int top, std::initializer_list<Skill> skills) {
        Pointi header(box.x + TEXT_INSET, top);
        _skillsPage.moveChild(&_skillGroupNames[group], header);
        _skillsPage.moveChild(&_skillGroupLevels[group], header);

        int y = top;
        int rows = 0;
        for (Skill skill : skills) {
            if (!character.getSkillValue(skill).level())
                continue;

            y += pitch;
            SkillRow &row = _skillRows.emplace_back();
            row.skill = skill;
            row.button = std::make_unique<Button>();
            row.name = std::make_unique<Label>();
            row.level = std::make_unique<Label>();
            Sizei size(box.w - 2 * TEXT_INSET, pitch - 1); // The hit area, a unit taller, ends at the next row.
            row.button->setId(fmt::format("CharacterScreen_Skill{}", std::to_underlying(skill)));
            row.button->clicked().connect(this, [skill] { raiseSkill(skill); });
            row.button->setHintFunction([skill] { return skillUpHint(skill); });
            row.button->setSize(size);
            setUpLabel(*row.name, font, LABEL_ALIGN_LEFT, {size.w, font->GetHeight()});
            setUpLabel(*row.level, font, LABEL_ALIGN_RIGHT, {size.w, font->GetHeight()});
            Pointi position(box.x + TEXT_INSET, y);
            _skillsPage.addChild(row.button.get(), position);
            _skillsPage.addChild(row.name.get(), position);
            _skillsPage.addChild(row.level.get(), position);
            addWidgetButton(row.button.get());
            rows++;
        }

        _noSkills[group].setVisible(rows == 0);
        if (rows == 0) {
            y += pitch;
            _skillsPage.moveChild(&_noSkills[group], {box.x + TEXT_INSET, y});
        }
        return y;
    };

    int top = 2 * font->GetHeight() + 5;
    int y = placeGroup(0, SKILLS_LEFT_BOX, top, allWeaponSkills());
    placeGroup(1, SKILLS_LEFT_BOX, y + 2 * font->GetHeight() - 10, allMagicSkills());
    y = placeGroup(2, SKILLS_RIGHT_BOX, top, allArmorSkills());
    placeGroup(3, SKILLS_RIGHT_BOX, y + 2 * font->GetHeight() - 10, allMiscSkills());
}

void GUIWindow_CharacterRecord::releaseSkillRows() {
    if (_skillsCharacterId == -1)
        return;
    _skillsCharacterId = -1;

    std::vector<Button *> keep;
    for (Button *button : widgetButtons())
        if (!std::ranges::contains(_skillRows, button, [](const SkillRow &row) { return row.button.get(); }))
            keep.push_back(button);
    removeWidgetButtons();
    for (Button *button : keep)
        addWidgetButton(button);
    for (SkillRow &row : _skillRows)
        for (Widget *widget : std::initializer_list<Widget *>{row.button.get(), row.name.get(), row.level.get()})
            _skillsPage.removeChild(widget);
    _skillRows.clear();
}

void GUIWindow_CharacterRecord::updateSkillsPage(const Character &character) {
    if (_skillsCharacterId != pParty->activeCharacterIndex())
        createSkillRows();

    _skillsTitle.setText(fmt::format("{} {::}{}", localization->str(LSTR_SKILLS_FOR), ui_character_header_text_color.tag(), character.name));
    _skillsSkillPoints.setText(fmt::format("{}: {::}{}", localization->str(LSTR_SKILL_POINTS),
                                           (character.uSkillPoints ? ui_character_bonus_text_color : ui_character_default_text_color).tag(),
                                           character.uSkillPoints));

    for (SkillRow &row : _skillRows) {
        Skill skill = row.skill;
        int level = character.getSkillValue(skill).level();
        Mastery mastery = character.getSkillValue(skill).mastery();
        bool investable = skills_max_level[skill] != 1;

        Color color = colorTable.White;
        Color masteryColor = ui_character_header_text_color;
        if (character.uSkillPoints > level && investable)
            color = ui_character_skill_upgradeable_color;
        if (row.button->isHovered()) {
            if (character.uSkillPoints > level && skills_max_level[skill] > level && investable) {
                color = ui_character_bonus_text_color;
            } else {
                color = ui_character_skill_default_color;
            }
            masteryColor = color;
        }

        std::string name(localization->skillName(skill));
        if (mastery != MASTERY_NOVICE)
            name = fmt::format("{} {::}{}", name, masteryColor.tag(), localization->masteryName(mastery));
        row.name->setColor(color);
        row.name->setText(std::move(name));
        row.level->setColor(color);
        row.level->setText(investable || mastery != MASTERY_NOVICE ? std::to_string(level) : "-");
    }
}

Skill GUIWindow_CharacterRecord::skillAt(Pointi point) const {
    for (const SkillRow &row : _skillRows)
        if (row.button->hitRect().contains(point))
            return row.skill;
    return SKILL_INVALID;
}

int GUIWindow_CharacterRecord::statAt(Pointi point) const {
    auto rowContains = [&](const GridPanel &grid, const Label &name) {
        return Recti(grid.rect().x, name.rect().y, grid.rect().w, name.rect().h).contains(point);
    };

    int index = 0;
    auto find = [&](const GridPanel &grid, std::span<const StatRow> rows) {
        for (const StatRow &row : rows) {
            if (rowContains(grid, row.name))
                return true;
            index++;
        }
        return false;
    };
    if (find(_attributesGrid, _attributes) || find(_vitalsGrid, _vitals))
        return index;
    for (const Label *label : {&_condition, &_quickSpell}) {
        if (rowContains(_conditionGrid, *label))
            return index;
        index++;
    }
    if (find(_levelGrid, _level) || find(_combatGrid, _combat) || find(_resistancesGrid, _resistances))
        return index;
    Recti skillPoints = _statsSkillPoints.rect(); // The label spans the header, its text is right-aligned in it.
    int textWidth = assets->pFontArrus->GetLineWidth(_statsSkillPoints.text());
    if (Recti(skillPoints.x + skillPoints.w - textWidth, skillPoints.y, textWidth, skillPoints.h).contains(point))
        return index;
    return -1;
}

void GUIWindow_CharacterRecord::updateStatsPage(Character &character) {
    _statsTitle.setColor(ui_character_header_text_color);
    _statsTitle.setText(NameAndTitle(character.name, character.classType));
    _statsSkillPoints.setText(fmt::format("{}: {::}{}", localization->str(LSTR_SKILL_POINTS),
                                          (character.uSkillPoints ? ui_character_bonus_text_color : ui_character_default_text_color).tag(),
                                          character.uSkillPoints));

    auto setPair = [](StatRow &row, LstrId name, int current, int maximum) {
        row.name.setText(std::string(localization->str(name)));
        row.value.setColor(UI_GetHealthManaAndOtherQualitiesStringColor(current, maximum));
        row.value.setText(std::to_string(current));
        row.slash.setText(" / ");
        row.maximum.setText(std::to_string(maximum));
        row.wide.setText("");
    };
    auto setWide = [](StatRow &row, LstrId name, Color color, std::string text) {
        row.name.setText(std::string(localization->str(name)));
        row.value.setText("");
        row.slash.setText("");
        row.maximum.setText("");
        row.wide.setColor(color);
        row.wide.setText(std::move(text));
    };

    setPair(_attributes[0], LSTR_MIGHT, character.GetActualMight(), character.GetBaseMight());
    setPair(_attributes[1], LSTR_INTELLECT, character.GetActualIntelligence(), character.GetBaseIntelligence());
    setPair(_attributes[2], LSTR_PERSONALITY, character.GetActualPersonality(), character.GetBasePersonality());
    setPair(_attributes[3], LSTR_ENDURANCE, character.GetActualEndurance(), character.GetBaseEndurance());
    setPair(_attributes[4], LSTR_ACCURACY, character.GetActualAccuracy(), character.GetBaseAccuracy());
    setPair(_attributes[5], LSTR_SPEED, character.GetActualSpeed(), character.GetBaseSpeed());
    setPair(_attributes[6], LSTR_LUCK, character.GetActualLuck(), character.GetBaseLuck());
    setPair(_vitals[0], LSTR_HIT_POINTS, character.health, character.GetMaxHealth());
    setPair(_vitals[1], LSTR_SPELL_POINTS, character.mana, character.GetMaxMana());
    setPair(_vitals[2], LSTR_ARMOR_CLASS, character.GetActualAC(), character.GetBaseAC());

    Condition condition = character.GetMajorConditionIdx();
    _condition.setText(fmt::format("{}: {::}{}", localization->str(LSTR_CONDITION), GetConditionDrawColor(condition).tag(),
                                   localization->characterConditionName(condition)));
    std::string spellName(localization->str(LSTR_NONE));
    if (character.uQuickSpell != SPELL_NONE)
        spellName = pSpellStats->pInfos[character.uQuickSpell].pShortName;
    _quickSpell.setText(fmt::format("{}: {}", localization->str(LSTR_QUICK_SPELL), spellName));

    setPair(_level[0], LSTR_AGE, character.GetActualAge(), character.GetBaseAge());
    setPair(_level[1], LSTR_LEVEL, character.GetActualLevel(), character.GetBaseLevel());
    setWide(_level[2], character.experience <= 9999999 ? LSTR_EXPERIENCE : LSTR_EXP, character.GetExperienceDisplayColor(),
            std::to_string(character.experience));

    std::array<std::pair<LstrId, std::string>, 4> combat = {{
        {LSTR_ATTACK, fmt::format("{:+}", character.GetActualAttack(false))},
        {LSTR_DAMAGE, character.GetMeleeDamageString()},
        {LSTR_SHOOT, fmt::format("{:+}", character.GetRangedAttack())},
        {LSTR_DAMAGE, character.GetRangedDamageString()},
    }};
    for (int i = 0; i < combat.size(); i++) {
        _combat[i].name.setText(std::string(localization->str(combat[i].first)));
        _combat[i].value.setText(combat[i].second);
    }

    std::array<std::pair<LstrId, DamageType>, 6> resistances = {{
        {LSTR_FIRE, DAMAGE_FIRE}, {LSTR_AIR, DAMAGE_AIR}, {LSTR_WATER, DAMAGE_WATER},
        {LSTR_EARTH, DAMAGE_EARTH}, {LSTR_MIND, DAMAGE_MIND}, {LSTR_BODY, DAMAGE_BODY},
    }};
    for (int i = 0; i < resistances.size(); i++) {
        auto [name, damageType] = resistances[i];
        Attribute resistance = *resistanceForDamageType(damageType);
        int current = character.GetActualResistance(resistance);
        int maximum = character.GetBaseResistance(resistance);
        if (character.isImmuneTo(damageType)) {
            setWide(_resistances[i], name, UI_GetHealthManaAndOtherQualitiesStringColor(current, maximum),
                    std::string(localization->str(LSTR_IMMUNE)));
        } else {
            setPair(_resistances[i], name, current, maximum);
        }
    }
}

void GUIWindow_CharacterRecord::updateAwardsPage() {
    if (_awardsCharacterId != pParty->activeCharacterIndex())
        fillAwardsData();
    const Character &character = pParty->activeCharacter();
    _awardsTitle.setText(fmt::format("{} {::}{}", localization->str(LSTR_AWARDS_FOR), ui_character_header_text_color.tag(),
                                     NameAndTitle(character.name, character.classType)));
    int start = _awardsScroll.value();
    if (_shownAwardsStart == start)
        return;
    _shownAwardsStart = start;

    for (std::unique_ptr<Label> &label : _awardLabels)
        _awardsPage.removeChild(label.get());
    _awardLabels.clear();

    GUIFont *font = assets->pFontArrus.get();
    int width = AWARDS_BOX.w - 2 * TEXT_INSET;
    int y = AWARDS_BOX.y + TEXT_INSET;
    for (int i = start; i < _achievedAwardsList.size(); i++) {
        std::string text = getAchievedAwardsString(i);
        std::unique_ptr<Label> label = std::make_unique<Label>();
        label->setFont(font);
        label->setWordWrap(true);
        label->setFixedWidth(width);
        label->setColor(ui_character_award_color[pAwards[_achievedAwardsList[i]].uPriority % 6]);
        int height = font->CalcTextHeight(text, width, 0); // What vanilla spaces the awards by, and fillAwardsData() too.
        label->setText(std::move(text));
        if (y + height > AWARDS_BOX.y + AWARDS_BOX.h - TEXT_INSET && !_awardLabels.empty())
            break; // Shown when the list is scrolled down.
        _awardsPage.addChild(label.get(), {AWARDS_BOX.x + TEXT_INSET, y});
        _awardLabels.push_back(std::move(label));
        y += height + AWARD_SPACING;
    }
}

void GUIWindow_CharacterRecord::fillAwardsData() {
    const Character &character = pParty->activeCharacter();

    _awardsCharacterId = pParty->activeCharacterIndex();
    _awardsScroll.setValue(0);
    _shownAwardsStart = -1;

    _achievedAwardsList.clear();
    for (AwardId awardId : allAwards())
        if (character._achievedAwardsBits[awardId] && !pAwards[awardId].pText.empty())
            _achievedAwardsList.push_back(awardId);

    std::ranges::stable_sort(_achievedAwardsList, std::less{}, [](AwardId award) { return pAwards[award].uPriority; });

    // The last value shows the last awards that fit.
    GUIFont *font = assets->pFontArrus.get();
    int width = AWARDS_BOX.w - 2 * TEXT_INSET;
    int space = AWARDS_BOX.h - 2 * TEXT_INSET;
    int maximum = _achievedAwardsList.size();
    int height = 0;
    while (maximum > 0) {
        height += font->CalcTextHeight(getAchievedAwardsString(maximum - 1), width, 0) + (height ? AWARD_SPACING : 0);
        if (height > space && maximum < _achievedAwardsList.size())
            break;
        maximum--;
    }
    _awardsScroll.setMaximum(maximum);
    _awardsScroll.setPageStep(std::max<int>(1, std::ssize(_achievedAwardsList) - maximum)); // As many as the last page shows.
}

//----- (00468F8A) --------------------------------------------------------
void OnPaperdollLeftClick(Pointi point, ItemSlot clickedSlot, bool ringViewShown) {
    ItemSlot pos = ITEM_SLOT_INVALID;

    // uint16_t v5; // ax@7
    // int equippos; // esi@27
    // int v8; // eax@29
    Skill pSkillType = SKILL_INVALID;

    ItemType pEquipType = ITEM_TYPE_INVALID;
    CastSpellInfo *pSpellInfo;

    InventoryEntry twohandedequip;
    Item _this;  // [sp+Ch] [bp-40h]@1
    _this.Reset();
    InventoryEntry mainhandequip = pParty->activeCharacter().inventory.entry(ITEM_SLOT_MAIN_HAND);
    InventoryEntry shieldequip = pParty->activeCharacter().inventory.entry(ITEM_SLOT_OFF_HAND);

    if (mainhandequip && mainhandequip->type() == ITEM_TYPE_TWO_HANDED)
        twohandedequip = mainhandequip;

    ItemId pickeditem = pParty->pPickedItem.itemId;

    if (pParty->pPickedItem.itemId != ITEM_NULL) {  // hold item
        pEquipType = pParty->pPickedItem.type();
        pSkillType = pParty->pPickedItem.skill();

        if (pSkillType == SKILL_SPEAR) {
            if (shieldequip) {
                // cant use spear in one hand till master
                if (pParty->activeCharacter().getActualSkillValue(SKILL_SPEAR).mastery() < MASTERY_MASTER) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);

                    return;
                }

                pickeditem = pParty->pPickedItem.itemId;
            }
        } else {
            if ((pSkillType == SKILL_SHIELD || pSkillType == SKILL_SWORD || pSkillType == SKILL_DAGGER) && mainhandequip &&
                mainhandequip->skill() == SKILL_SPEAR) {
                // cant use spear in one hand till master
                if (pParty->activeCharacter().getActualSkillValue(SKILL_SPEAR).mastery() < MASTERY_MASTER) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
            }
        }

        if (!pParty->activeCharacter().CanEquip_RaceAndAlignmentCheck(pickeditem)) {  // special item checks
            pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
            return;
        }

        switch (pEquipType) {
            case ITEM_TYPE_BOW:
            case ITEM_TYPE_ARMOUR:
            case ITEM_TYPE_HELMET:
            case ITEM_TYPE_BELT:
            case ITEM_TYPE_CLOAK:
            case ITEM_TYPE_GAUNTLETS:
            case ITEM_TYPE_BOOTS:
            case ITEM_TYPE_AMULET: {
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {  // hasnt got the skill to use that
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }

                if (pParty->activeCharacter().hasUnderwaterSuitEquipped() && (pEquipType != ITEM_TYPE_ARMOUR || engine->IsUnderwater())) {  // cant put anything on wearing wetsuit
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }

                bool puttingWetsuitsOn = pParty->pPickedItem.itemId == ITEM_QUEST_WETSUIT;
                bool takingWetsuitsOff = false;

                assert(itemSlotsForItemType(pEquipType).size() == 1);
                ItemSlot slot = itemSlotsForItemType(pEquipType)[0];
                if (InventoryEntry entry = pParty->activeCharacter().inventory.entry(slot)) {
                    Item tmpItem = pParty->activeCharacter().inventory.take(entry);
                    takingWetsuitsOff = tmpItem.itemId == ITEM_QUEST_WETSUIT;
                    pParty->activeCharacter().inventory.equip(slot, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmpItem);
                } else {
                    // Need to check canEquip here b/c we can run out of inventory space. The branch above doesn't need
                    // this check b/c we're freeing space first.
                    if (pParty->activeCharacter().inventory.canEquip(slot)) {
                        pParty->activeCharacter().inventory.equip(slot, pParty->takeHoldingItem());
                    } else {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                }

                if (puttingWetsuitsOn)
                    WetsuitOn(pParty->activeCharacterIndex());
                if (takingWetsuitsOff)
                    WetsuitOff(pParty->activeCharacterIndex());

                return;
            }

            case ITEM_TYPE_RING:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped()) {  // cant put anything
                                                                                        // on wearing wetsuit
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }

                if (!ringViewShown) {
                    for (ItemSlot equippos : allRingSlots()) {
                        if (pParty->activeCharacter().inventory.canEquip(equippos)) {
                            pParty->activeCharacter().inventory.equip(equippos, pParty->takeHoldingItem());
                            return;
                        }
                    }

                    // cant fit rings so swap out
                    InventoryEntry freeslot = pParty->activeCharacter().inventory.entry(ITEM_SLOT_RING6);  // slot of last ring
                    if (!freeslot) {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }

                    Item tmp = pParty->activeCharacter().inventory.take(freeslot);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_RING6, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                    return;

                } else {  // rings displayed if in ring area
                    if (std::ranges::contains(allRingSlots(), clickedSlot))
                        pos = clickedSlot;

                    if (pos != ITEM_SLOT_INVALID) {  // we have a position to aim for
                        InventoryEntry entry = pParty->activeCharacter().inventory.entry(pos);
                        if (!entry) {  // no item in slot so just drop
                            if (pParty->activeCharacter().inventory.canEquip(pos)) {  // drop ring into free space
                                pParty->activeCharacter().inventory.equip(pos, pParty->takeHoldingItem());
                                return;
                            }
                        } else {  // item so swap out
                            Item tmp = pParty->activeCharacter().inventory.take(entry);
                            pParty->activeCharacter().inventory.equip(pos, pParty->takeHoldingItem());
                            pParty->setHoldingItem(tmp);
                            return;
                        }
                    } else {  // not click on right area so exit
                        return;
                    }

                    return;  // shouldnt get here but in case??
                }

            case ITEM_TYPE_SHIELD:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped()) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
                if (shieldequip) {
                    Item tmp = pParty->activeCharacter().inventory.take(shieldequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                    if (!twohandedequip)
                        return;
                } else {
                    if (!pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_OFF_HAND)) {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                    if (!twohandedequip) {
                        pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                        return;
                    }
                    Item tmp = pParty->activeCharacter().inventory.take(twohandedequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                }
                return;
            case ITEM_TYPE_SINGLE_HANDED:
            case ITEM_TYPE_WAND:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped() && !isAncientWeapon(pParty->pPickedItem.itemId)) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
                // dagger at expert or sword at master in left hand
                if (pSkillType == SKILL_DAGGER && (pParty->activeCharacter().getActualSkillValue(SKILL_DAGGER).mastery() >= MASTERY_EXPERT)
                    || pSkillType == SKILL_SWORD && (pParty->activeCharacter().getActualSkillValue(SKILL_SWORD).mastery() >= MASTERY_MASTER)) {
                    if (Paperdoll::isOverOffHand(point)) {
                        if (!twohandedequip) {
                            if (shieldequip) {
                                Item tmp = pParty->activeCharacter().inventory.take(shieldequip);
                                pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                                pParty->setHoldingItem(tmp);
                                if (pEquipType != ITEM_TYPE_WAND)
                                    return;
                                break;
                            }
                            if (!pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_OFF_HAND)) {
                                pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                                return;
                            }
                            pParty->activeCharacter().inventory.equip(ITEM_SLOT_OFF_HAND, pParty->takeHoldingItem());
                            if (pEquipType != ITEM_TYPE_WAND) return;
                            break;
                        }
                    }
                }
                if (!mainhandequip) {
                    if (!pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_MAIN_HAND)) {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    if (pEquipType != ITEM_TYPE_WAND) return;
                    break;
                }

                {
                    Item tmp = pParty->activeCharacter().inventory.take(mainhandequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                    break;
                }
            case ITEM_TYPE_TWO_HANDED:
                if (pParty->activeCharacter().hasUnderwaterSuitEquipped()) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                if (!pParty->activeCharacter().HasSkill(pSkillType)) {
                    pParty->activeCharacter().playReaction(SPEECH_CANT_EQUIP);
                    return;
                }
                if (mainhandequip) {
                    if (shieldequip) {
                        pAudioPlayer->playUISound(SOUND_error);
                        return;
                    }
                    Item tmp = pParty->activeCharacter().inventory.take(mainhandequip);
                    pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    pParty->setHoldingItem(tmp);
                } else {
                    if (shieldequip) {
                        Item tmp = pParty->activeCharacter().inventory.take(shieldequip);
                        pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                        pParty->setHoldingItem(tmp);
                    } else if (pParty->activeCharacter().inventory.canEquip(ITEM_SLOT_MAIN_HAND)) {
                        pParty->activeCharacter().inventory.equip(ITEM_SLOT_MAIN_HAND, pParty->takeHoldingItem());
                    } else {
                        pAudioPlayer->playUISound(SOUND_error); // Out of inventory space.
                        return;
                    }
                }
                return;
                //-------------------------------------------------------------------------------
            default:
                pParty->activeCharacter().useItem(pParty->activeCharacterIndex(), false);
                return;
        }
        return;
    }

    // no hold item

    // check if on rings screen - it doesnt use zbuffer
    if (ringViewShown) {
        pos = clickedSlot;

        InventoryEntry entry;
        if (pos != ITEM_SLOT_INVALID)
            entry = pParty->activeCharacter().inventory.entry(pos);

        if (!entry) return;
        // pParty->activeCharacter().get

        // enchant / recharge item
        if (IsEnchantingInProgress) {
            pSpellInfo = pGUIWindow_CastTargetedSpell->spellInfo();
            pSpellInfo->flags &= ~ON_CAST_TargetedEnchantment;
            pSpellInfo->targetCharacterIndex = pParty->activeCharacterIndex();
            pSpellInfo->targetInventoryIndex = entry.index();

            ptr_50C9A4_ItemToEnchant = entry.get();
            IsEnchantingInProgress = false;
            engine->_messageQueue->clear();
            mouse->SetCursorImage("MICON1");
            AfterEnchClickEscapeTimeout = Duration::fromRealtimeSeconds(2);
        } else if (!ptr_50C9A4_ItemToEnchant) {
            pParty->setHoldingItem(pParty->activeCharacter().inventory.take(entry));
        }

        // for (unsigned i = 0; i < 6; ++i)
        //{
        // if (!player->pEquipment.uRings[i])
        //  continue;

        // CharacterUI_DrawItem(pPaperdollRingsX[i], pPaperdollRingsY[i],
        // &player->pInventoryItemList[player->pEquipment.uRings[i] - 1],
        //  player->pEquipment.uRings[i]);
        //}
        // if (player->pEquipment.uAmulet)
        // CharacterUI_DrawItem(493, 91, player->GetAmuletItem(),
        // player->pEquipment.uAmulet);
        // if (player->pEquipment.uGlove)
        // CharacterUI_DrawItem(586, 88, player->GetGloveItem(),
        // player->pEquipment.uGlove);

    } else {  // z picking as before
        pos = clickedSlot;
        InventoryEntry entry;
        if (pos != ITEM_SLOT_INVALID)
            entry = pParty->activeCharacter().inventory.entry(pos);

        if (entry) {
            pEquipType = entry->type();
            if (entry->itemId == ITEM_QUEST_WETSUIT) {
                if (engine->IsUnderwater()) {
                    pAudioPlayer->playUISound(SOUND_error);
                    return;
                }
                WetsuitOff(pParty->activeCharacterIndex());
            }

            if (IsEnchantingInProgress) {
                pSpellInfo = pGUIWindow_CastTargetedSpell->spellInfo();
                pSpellInfo->flags &= ~ON_CAST_TargetedEnchantment;
                pSpellInfo->targetCharacterIndex = pParty->activeCharacterIndex();
                pSpellInfo->targetInventoryIndex = entry.index();

                ptr_50C9A4_ItemToEnchant = entry.get();
                IsEnchantingInProgress = false;
                engine->_messageQueue->clear();
                mouse->SetCursorImage("MICON1");
                AfterEnchClickEscapeTimeout = Duration::fromRealtimeSeconds(2);
            } else if (!ptr_50C9A4_ItemToEnchant) {
                pParty->setHoldingItem(pParty->activeCharacter().inventory.take(entry));
            }
        } else {
            if (InventoryEntry entry = pParty->activeCharacter().inventory.entry(ITEM_SLOT_BOW))
                pParty->setHoldingItem(pParty->activeCharacter().inventory.take(entry));
        }
    }
}
