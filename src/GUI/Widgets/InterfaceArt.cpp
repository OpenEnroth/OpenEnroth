#include "InterfaceArt.h"

#include <array>
#include <cassert>
#include <memory>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/mm7_data.h"
#include "Engine/Tables/IconFrameTable.h"

#include "GUI/GUIFont.h"

#include "Library/Color/ColorTable.h"

#include "Utility/String/Format.h"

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

std::shared_ptr<GraphicsImage> parchment;
std::shared_ptr<GraphicsImage> messagebox_corner_x;       // 5076AC
std::shared_ptr<GraphicsImage> messagebox_corner_y;       // 5076B4
std::shared_ptr<GraphicsImage> messagebox_corner_z;       // 5076A8
std::shared_ptr<GraphicsImage> messagebox_corner_w;       // 5076B0
std::shared_ptr<GraphicsImage> messagebox_border_top;     // 507698
std::shared_ptr<GraphicsImage> messagebox_border_bottom;  // 5076A4
std::shared_ptr<GraphicsImage> messagebox_border_left;    // 50769C
std::shared_ptr<GraphicsImage> messagebox_border_right;   // 5076A0

std::shared_ptr<GraphicsImage> ui_exit_cancel_button_background;
std::shared_ptr<GraphicsImage> game_ui_right_panel_frame;
std::shared_ptr<GraphicsImage> dialogue_ui_x_ok_u;
std::shared_ptr<GraphicsImage> dialogue_ui_x_x_u;
std::shared_ptr<GraphicsImage> ui_btn_npc_right;
std::shared_ptr<GraphicsImage> ui_btn_npc_left;
std::shared_ptr<GraphicsImage> ui_leather_mm7;

std::array<std::shared_ptr<GraphicsImage>, 14> party_buff_icons;
unsigned int uIconIdx_FlySpell;
unsigned int uIconIdx_WaterWalk;

Color uGameUIFontMain;
Color uGameUIFontShadow;

void loadInterfaceFonts() {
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

//----- (004226EF) --------------------------------------------------------
void loadInterfaceArt(PartyAlignment alignment) {
    if (!parchment)
        parchment = assets->getIcon("parchment");

    if (alignment == PartyAlignment_Evil) {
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
    } else if (alignment == PartyAlignment_Neutral) {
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
    } else if (alignment == PartyAlignment_Good) {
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
    dialogue_ui_x_x_u = assets->getIcon("x_x_u");
    dialogue_ui_x_ok_u = assets->getIcon("x_ok_u");

    game_ui_tome_quests = assets->getIcon("ib-td1-A");
    game_ui_tome_autonotes = assets->getIcon("ib-td2-A");
    game_ui_tome_maps = assets->getIcon("ib-td3-A");
    game_ui_tome_calendar = assets->getIcon("ib-td4-A");
    game_ui_tome_storyline = assets->getIcon("ib-td5-A");

    for (unsigned i = 0; i < 14; ++i)
        party_buff_icons[i] = assets->getImage_Buff(fmt::format("isn-{:02}", i + 1));

    uIconIdx_FlySpell = pIconsFrameTable->animationId("spell21");
    uIconIdx_WaterWalk = pIconsFrameTable->animationId("spell27");
}
