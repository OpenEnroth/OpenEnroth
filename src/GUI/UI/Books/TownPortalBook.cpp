#include "TownPortalBook.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Pid.h"
#include "Engine/SaveLoad.h"
#include "Engine/Objects/Actor.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UIGame.h"

#include "Media/Audio/AudioPlayer.h"

#include "Io/Mouse.h"

#include "Library/Geometry/Rect.h"

struct TownPortalData {
    Vec3f pos;
    int viewYaw;
    int viewPitch;
    MapId mapInfoID;
    QuestBit qBit;
};

static const int TOWN_PORTAL_DESTINATION_COUNT = 6;
static const int TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS = 6 + 14;

std::array<TownPortalData, TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS> townPortalList = {{
    {Vec3f( -5121,   2107,    1), 1536, 0, MAP_CASTLE_HARMONDALE,    QBIT_TOWN_PORTAL_TO_HARMONDALE},
    {Vec3f(-15148, -10240, 1473),    0, 0, MAP_TULAREAN_FOREST,      QBIT_TOWN_PORTAL_TO_TULAREAN_FOREST},
    {Vec3f(-10519,   5375,  753),  512, 0, MAP_ERATHIA,              QBIT_TOWN_PORTAL_TO_ERATHIA},
    {Vec3f(  3114, -11055,  513),    0, 0, MAP_MOUNT_NIGHON,         QBIT_TOWN_PORTAL_TO_MOUNT_NIGHON},
    {Vec3f(  -158,   7624,    1),  512, 0, MAP_CELESTE,              QBIT_TOWN_PORTAL_TO_CELESTE},
    {Vec3f( -1837,  -4247,   65),   65, 0, MAP_PIT,                  QBIT_TOWN_PORTAL_TO_THE_PIT},
    // cheats
    {Vec3f( 14500,  20300,   450), 1800, 0, MAP_AVLEE,               QBIT_INVALID},
    {Vec3f( -2500,   3000,  2100), 1024, 0, MAP_BARROW_DOWNS,        QBIT_INVALID},
    {Vec3f( 10000,  18000,    50), 1024, 0, MAP_BRACADA_DESERT,      QBIT_INVALID},
    {Vec3f(-17000,  18000,    50),    0, 0, MAP_DEYJA,               QBIT_INVALID},
    {Vec3f( 12000, -10000,   400), 1024, 0, MAP_TATALIA,             QBIT_INVALID}, // near swamps
    //{Vec3f(16000, 15000,  3100),  300, 0, MAP_TATALIA,             QBIT_INVALID}, // alternative location - near mercenary guild
    {Vec3f( -5000,     25,   600),    0, 0, MAP_EVENMORN_ISLAND,     QBIT_INVALID}, // in a center of map :)
    //{Vec3f( -4868,   25,   100),    0, 0, MAP_EVENMORN_ISLAND,     QBIT_INVALID}, // alternative location - near ship
    {Vec3f( 10600,   9900,   100),    0, 0, MAP_EMERALD_ISLAND,      QBIT_INVALID},
    {Vec3f( 15000,   4500,  1000), 1400, 0, MAP_LAND_OF_THE_GIANTS,  QBIT_INVALID},
    {Vec3f(     0,  16000,  2500), 1000, 0, MAP_SHOALS,              QBIT_INVALID},
    {Vec3f( -2500,   3400,    50),    0, 0, MAP_CELESTE,             QBIT_INVALID},
    {Vec3f( -3642,  10830, -1550),    0, 0, MAP_CASTLE_NAVAN,        QBIT_INVALID},
    {Vec3f( -5640,   -253,   550),  600, 0, MAP_CASTLE_GRYPHONHEART, QBIT_INVALID},
    {Vec3f( -3492,  12500,  1121),  512, 0, MAP_CASTLE_LAMBENT,      QBIT_INVALID},
    {Vec3f( -9916, -18482, -2800), 1024, 0, MAP_CASTLE_GLOAMING,     QBIT_INVALID},
}};

// MM8 destinations in marker order. Positions and map rows are the six records at mm8.exe .data 0x4fca88, each {x, y, z, yaw,
// row} in 20 bytes, with map = row + MAP_LAST_MM7. The records hold no look angle, so the pitch is 0. Quest bits are the ones
// each town's first-visit or fountain event sets: Ravenshore out02 ev104, Alvar out03 ev104, Shadowspire out06 ev104, Regna
// out13 ev104, Balthazar Lair d24.blv ev451, Dagger Wound out01 ev3.
static const std::array<TownPortalData, TOWN_PORTAL_DESTINATION_COUNT> townPortalListMm8 = {{
    {Vec3f(    -8,  15447,  448), 512, 0, MAP_MM8_ALVAR,                static_cast<QuestBit>(181)},
    {Vec3f( 10296, -12283,    1),   0, 0, MAP_MM8_RAVENSHORE,           static_cast<QuestBit>(180)},
    {Vec3f( -1632,  -1630, -2239), 776, 0, MAP_MM8_BALTHAZAR_LAIR,      static_cast<QuestBit>(184)},
    {Vec3f(  2579,  -1597,   384), 512, 0, MAP_MM8_REGNA,                static_cast<QuestBit>(183)},
    {Vec3f( -7088, -15860,    97),   0, 0, MAP_MM8_SHADOWSPIRE,          static_cast<QuestBit>(182)},
    {Vec3f(  7924,   5335,   737), 897, 0, MAP_MM8_DAGGER_WOUND_ISLAND,  static_cast<QuestBit>(185)},
}};

// Measured, not read: sizes are the tp* icons' bitmap sizes in icons.lod, and each corner is where that icon
// matches the retail townport background, plus (8, 8) for the window.
static const std::array<Recti, TOWN_PORTAL_DESTINATION_COUNT> townPortalButtonsPosMm8 = {{
    {277,  44, 55, 50}, // tpharmndy, Alvar
    {282, 182, 62, 43}, // tpelf, Ravenshore
    { 22, 306, 63, 64}, // tpwarlock, Balthazar Lair
    {212, 356, 73, 46}, // tpisland, Regna
    {452, 135, 76, 53}, // tpheaven, Shadowspire
    {468, 311, 61, 49}, // tphell, Dagger Wound
}};

static std::array<Recti, TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS> townPortalButtonsPos = {{
    {260, 206, 80, 55}, // Harmondale
    {324,  84, 66, 56}, // Tularean forest
    {147, 182, 68, 65}, // Erathia
    {385, 239, 72, 67}, // Nighon
    {390,  17, 67, 67}, // Celeste
    { 19, 283, 74, 59}, // Pit

    {220,  17, 39, 36}, // Avlee, above Tularean forest
    {260, 283, 39, 36}, // Barrow downs, below Harmondale
    {147, 262, 39, 36}, // Bracada, below Erathia
    {224, 104, 39, 36}, // Dejya, to the left of Tularean forest
    { 67, 182, 39, 36}, // Tatalia, to the left of Erathia
    { 10, 182, 39, 36}, // Evenmourn island, to the left of Tatalia
    { 19, 123, 39, 36}, // Emerald island, above Pit
    {355, 159, 39, 36}, // Eofol above of Nighon
    {150,  17, 39, 36}, // Shoals, to the NW of Avlee
    {340,  17, 39, 36}, // Celeste training
    {284,  84, 39, 36}, // Navan throne room
    {147, 142, 39, 36}, // Gryphonheart throne room
    {400,  87, 39, 36}, // Lambent throne room
    { 19, 243, 39, 36}, // Gloaming throne room
}};

static const TownPortalData &townPortalData(int i) {
    return gameType() == GAME_TYPE_MM8 ? townPortalListMm8[i] : townPortalList[i];
}

static const Recti &townPortalButtonRect(int i) {
    return gameType() == GAME_TYPE_MM8 ? townPortalButtonsPosMm8[i] : townPortalButtonsPos[i];
}

static std::array<std::shared_ptr<GraphicsImage>, TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS> ui_book_townportal_icons;

std::shared_ptr<GraphicsImage> ui_book_townportal_background;
std::shared_ptr<GraphicsImage> ui_townportal_cheat_destination_icon;

// MM8's Close button sits at (553,448) here, not at the other books' (555,445). This screen has
// its own "townport" background.
static const Pointi kMm8TownPortalCloseButtonPos = {553, 448};

GUIWindow_TownPortalBook::GUIWindow_TownPortalBook(Pid casterPid, SpellCastFlags castFlags)
        : _casterPid(casterPid), _castFlags(castFlags) {
    this->eWindowType = WINDOW_TOWN_PORTAL;

    ui_book_townportal_background = assets->getIcon("townport");

    ui_book_townportal_icons[0] = assets->getIcon("tpharmndy");
    ui_book_townportal_icons[1] = assets->getIcon("tpelf");
    ui_book_townportal_icons[2] = assets->getIcon("tpwarlock");
    ui_book_townportal_icons[3] = assets->getIcon("tpisland");
    ui_book_townportal_icons[4] = assets->getIcon("tpheaven");
    ui_book_townportal_icons[5] = assets->getIcon("tphell");

    // cheat locations (debug.TownPortal-only). MM8 ships no equivalent for
    // "tab-an-2a"/"tab-an-2b", the debug-only draw call is a no-op on the null texture.
    if (gameType() != GAME_TYPE_MM8) {
        ui_townportal_cheat_destination_icon = assets->getImage_ColorKey("tab-an-2a");
        for (int i = TOWN_PORTAL_DESTINATION_COUNT; i < TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS; ++i) {
            ui_book_townportal_icons[i] = assets->getImage_ColorKey("tab-an-2b");
        }
    }

    int count = TOWN_PORTAL_DESTINATION_COUNT;
    if (engine->config->debug.TownPortal.value() && gameType() != GAME_TYPE_MM8) {
        count = TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS;
    }
    for (int i = 0; i < count; ++i) {
        CreateButton(fmt::format("TownPortalBook_Marker{}", i), townPortalButtonRect(i).topLeft(), townPortalButtonRect(i).size(), BUTTON_TYPE_NORMAL, UIMSG_HintTownPortal, UIMSG_ClickTownInTP, i);
    }

    if (gameType() == GAME_TYPE_MM8) {
        // Real MM8 Close button position/size (see kMm8TownPortalCloseButtonPos above) -
        // re-positions the clickable rect the base ctor already created at MM7's slot.
        for (GUIButton *button : vButtons) {
            if (button->id == "Book_Close") {
                button->rect = Recti(kMm8TownPortalCloseButtonPos, ui_exit_cancel_button_background->size());
                break;
            }
        }
    }
}

void GUIWindow_TownPortalBook::Update() {
    bool isMm8 = gameType() == GAME_TYPE_MM8;
    if (!isMm8)
        render->DrawQuad2D(ui_exit_cancel_button_background, {471, 445});

    Pointi cursorPos = mouse->position();
    bool townPortalCheats = engine->config->debug.TownPortal.value() && !isMm8;
    int count = townPortalCheats ? TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS : TOWN_PORTAL_DESTINATION_COUNT;

    render->DrawQuad2D(ui_book_townportal_background, {8, 8});
    if (!isMm8)
        render->DrawQuad2D(ui_exit_cancel_button_background, {471, 445});

    if (townPortalCheats) {
        // draw grey icons for cheat locations
        // ordinary locations are in the background image already
        for (int i = TOWN_PORTAL_DESTINATION_COUNT; i < TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS; ++i) {
            render->DrawQuad2D(ui_townportal_cheat_destination_icon, townPortalButtonRect(i).topLeft());
        }
    }

    // highlight the covered location
    for (int i = 0; i < count; ++i) {
        if (townPortalCheats || pParty->_questBits[townPortalData(i).qBit]) {
            if (townPortalButtonRect(i).contains(cursorPos)) {
                render->DrawQuad2D(ui_book_townportal_icons[i], townPortalButtonRect(i).topLeft());
            }
        }
    }

    DrawTitleText(assets->pFontBookTitle.get(), 0, 22, colorTable.White, localization->str(LSTR_TOWN_PORTAL), 3, pViewport);

    // Drawn last (not at the top of Update() like MM7's line above) so the background fill above
    // doesn't paint over it - see kMm8TownPortalCloseButtonPos's own comment.
    if (isMm8)
        render->DrawQuad2D(ui_exit_cancel_button_background, kMm8TownPortalCloseButtonPos);
}

void GUIWindow_TownPortalBook::clickTown(int townId) {
    // check if tp location is unlocked
    if (!engine->config->debug.TownPortal.value() && !pParty->_questBits[townPortalData(townId).qBit])
        return;

    // begin TP
    autoSave();
    // if in current map
    // TODO(Nik-RE-dev): need separate function for teleportation to other maps
    if (engine->_currentLoadedMapId == townPortalData(townId).mapInfoID) {
        pParty->pos = townPortalData(townId).pos;
        pParty->uFallStartZ = pParty->pos.z;
        pParty->_viewYaw = townPortalData(townId).viewYaw;
        pParty->_viewPitch = townPortalData(townId).viewPitch;
    } else {  // if change map
        onMapLeave();
        engineFlags |= ENGINE_SKIP_NEXT_WORLD_UPDATE;
        uGameState = GAME_STATE_CHANGE_LOCATION;
        engine->_pendingTransition = MapDestination(townPortalData(townId).mapInfoID,
                                                    PartyPlacement(townPortalData(townId).pos, townPortalData(townId).viewYaw, townPortalData(townId).viewPitch, 0));
        Actor::InitializeActors();
    }

    assert(_casterPid.type() == OBJECT_Character);

    int casterId = _casterPid.id();
    if (casterId < pParty->pCharacters.size()) {
        // Town portal cast by character
        Mastery mastery;
        Character &character = pParty->pCharacters[casterId];
        if (engine->config->debug.AllMagic.value()) {
            mastery = MASTERY_GRANDMASTER;
        } else if (_castFlags & ON_CAST_CastViaScroll) {
            // Cast from scroll
            mastery = SCROLL_OR_NPC_SPELL_SKILL_VALUE.mastery();
        } else {
            mastery = character.getActualSkillValue(SKILL_WATER).mastery();
            character.SpendMana(pSpellDatas[SPELL_WATER_TOWN_PORTAL].mana_per_skill[mastery]);
        }

        Duration sRecoveryTime = pSpellDatas[SPELL_WATER_TOWN_PORTAL].recovery_per_skill[mastery];
        if (pParty->bTurnBasedModeOn) {
            pParty->pTurnBasedCharacterRecoveryTimes[casterId] = sRecoveryTime;
            character.SetRecoveryTime(sRecoveryTime);
            pTurnEngine->ApplyPlayerAction();
        } else {
            character.SetRecoveryTime(debug_non_combat_recovery_mul * flt_debugrecmod3 * sRecoveryTime);
        }
    } else {
        // Town portal cast by hireling
        pParty->pHirelings[casterId - pParty->pCharacters.size()].hasUsedAbility = 1;
    }

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 1, 0);
}

std::vector<std::pair<int, std::string>> GUIWindow_TownPortalBook::listTowns() const {
    const bool cheats = engine->config->debug.TownPortal.value() && gameType() != GAME_TYPE_MM8;
    const int count = cheats ? TOWN_PORTAL_DESTINATION_COUNT_WITH_CHEATS : TOWN_PORTAL_DESTINATION_COUNT;
    std::vector<std::pair<int, std::string>> result;
    for (int i = 0; i < count; ++i)
        if (engine->config->debug.TownPortal.value() || pParty->_questBits[townPortalData(i).qBit])
            result.emplace_back(i, pMapTable->pInfos[townPortalData(i).mapInfoID].name);
    return result;
}

void GUIWindow_TownPortalBook::hintTown(int townId) {
    if (!engine->config->debug.TownPortal.value() && !pParty->_questBits[townPortalData(townId).qBit]) {
        render->DrawQuad2D(game_ui_statusbar, {0, 352}); // TODO(captainurist): engine->_statusBar->smthSmth()???
        return;
    }

    engine->_statusBar->setPermanent(LSTR_TOWN_PORTAL_TO_S, pMapTable->pInfos[townPortalData(townId).mapInfoID].name);
}
