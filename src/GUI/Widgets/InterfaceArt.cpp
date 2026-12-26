#include "InterfaceArt.h"

#include <array>
#include <memory>

#include "Engine/Graphics/Image.h"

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

std::shared_ptr<GraphicsImage> game_ui_minimap_frame;    // 5079D8
std::shared_ptr<GraphicsImage> game_ui_minimap_compass;  // 5079B4
std::array<std::shared_ptr<GraphicsImage>, 8> game_ui_minimap_dirs;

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

std::shared_ptr<GraphicsImage> game_ui_evtnpc;  // 50795C

std::shared_ptr<GraphicsImage> game_ui_player_selection_frame;  // 50C98C
std::shared_ptr<GraphicsImage> game_ui_player_alert_yellow;     // 5079C8
std::shared_ptr<GraphicsImage> game_ui_player_alert_red;        // 5079CC
std::shared_ptr<GraphicsImage> game_ui_player_alert_green;      // 5079D0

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

std::shared_ptr<GraphicsImage> _591428_endcap;
std::shared_ptr<GraphicsImage> ui_character_inventory_background;
