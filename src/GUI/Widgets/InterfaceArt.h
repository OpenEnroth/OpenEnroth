#pragma once

#include <array>
#include <memory>

#include "Engine/PartyEnums.h"

#include "Library/Color/Color.h"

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

extern std::shared_ptr<GraphicsImage> game_ui_minimap_frame;   // 5079D8
extern std::shared_ptr<GraphicsImage> game_ui_minimap_compass; // 5079B4
extern std::array<std::shared_ptr<GraphicsImage>, 8> game_ui_minimap_dirs;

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

extern std::shared_ptr<GraphicsImage> game_ui_evtnpc; // 50795C

extern std::shared_ptr<GraphicsImage> game_ui_player_selection_frame; // 50C98C
extern std::shared_ptr<GraphicsImage> game_ui_player_alert_yellow;    // 5079C8
extern std::shared_ptr<GraphicsImage> game_ui_player_alert_red;       // 5079CC
extern std::shared_ptr<GraphicsImage> game_ui_player_alert_green;     // 5079D0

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

extern std::shared_ptr<GraphicsImage> _591428_endcap;
extern std::shared_ptr<GraphicsImage> ui_character_inventory_background;

extern std::shared_ptr<GraphicsImage> parchment;
extern std::shared_ptr<GraphicsImage> messagebox_corner_x;      // 5076AC
extern std::shared_ptr<GraphicsImage> messagebox_corner_y;      // 5076B4
extern std::shared_ptr<GraphicsImage> messagebox_corner_z;      // 5076A8
extern std::shared_ptr<GraphicsImage> messagebox_corner_w;      // 5076B0
extern std::shared_ptr<GraphicsImage> messagebox_border_top;    // 507698
extern std::shared_ptr<GraphicsImage> messagebox_border_bottom; // 5076A4
extern std::shared_ptr<GraphicsImage> messagebox_border_left;   // 50769C
extern std::shared_ptr<GraphicsImage> messagebox_border_right;  // 5076A0

extern std::shared_ptr<GraphicsImage> ui_exit_cancel_button_background;
extern std::shared_ptr<GraphicsImage> game_ui_right_panel_frame;
extern std::shared_ptr<GraphicsImage> dialogue_ui_x_ok_u;
extern std::shared_ptr<GraphicsImage> dialogue_ui_x_x_u;
extern std::shared_ptr<GraphicsImage> ui_btn_npc_right;
extern std::shared_ptr<GraphicsImage> ui_btn_npc_left;
extern std::shared_ptr<GraphicsImage> ui_leather_mm7;

extern std::array<std::shared_ptr<GraphicsImage>, 14> party_buff_icons;
extern unsigned int uIconIdx_FlySpell;
extern unsigned int uIconIdx_WaterWalk;

extern Color uGameUIFontMain; // Text of the status bar, the food and the gold.
extern Color uGameUIFontShadow;

/**
 * Loads the fonts that most screens use.
 */
void loadInterfaceFonts();

/**
 * Loads the pictures of the interface in the skin of an alignment, and sets the text color of the status bar, the food
 * and the gold.
 *
 * @param alignment                     The party's alignment.
 * @offset 0x4226EF
 */
void loadInterfaceArt(PartyAlignment alignment);
