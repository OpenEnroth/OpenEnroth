#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numbers>
#include <string>
#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Party.h"
#include "Engine/Resources/LOD.h"
#include "Engine/Snapshots/CompositeSnapshots.h"

#include "GUI/GUIWindow.h"

#include "Library/Logger/Logger.h"
#include "Library/LodFormats/LodFormats.h"
#include "Library/Lod/LodEnums.h"
#include "Library/Lod/LodReader.h"
#include "Library/Platform/Interface/PlatformEnums.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Segment.h"

namespace {

void logPartyState(std::string_view label) {
    MM_INFO("[SaveFixture] {}: map='{}' pos=({}, {}, {}) party_size={} level={} gold={} food={}",
                  label,
                  pMapTable->pInfos[engine->_currentLoadedMapId].name,
                  pParty->pos.x, pParty->pos.y, pParty->pos.z,
                  pParty->activeCharacterCount(),
                  pParty->activeCharacter().GetActualLevel(),
                  pParty->GetGold(),
                  pParty->GetFood());
}

} // namespace

// The map delta header's last three dwords were written uninitialised, and the original crashed on entering a
// map whose delta carried garbage there. An original-written delta has no use for them in a fork save.
GAME_TEST(MM8, SaveFixture_MapDeltaHeaderUnmodelledDwordsAreZero) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);

    LodReader saved(game.saveGame(), LOD_ALLOW_DUPLICATES);
    int visited = 0;
    for (const std::string &name : saved.ls()) {
        if ((!name.ends_with(".ddm") && !name.ends_with(".dlv")) || name.starts_with("mm8"))
            continue; // The mm8* entries are the fork's own side channels, not map deltas.
        Blob delta = lod::decodeMaybeCompressed(saved.read(name));
        if (delta.size() < sizeof(LocationHeader_MM7))
            continue;
        LocationHeader_MM7 header;
        std::memcpy(&header, delta.data(), sizeof(header));
        if (header.totalFacesCount == 0)
            continue; // Never entered, the original leaves such a delta zeroed.
        visited++;
        EXPECT_EQ(header.field_1C, 0) << name;
        EXPECT_EQ(header.field_20, 0) << name;
        EXPECT_EQ(header.field_24, 0) << name;
    }
    EXPECT_GT(visited, 0);
}

// `SaveFixture_ForkRoundTrip` above only asserts party-level fields (gold/food/level), and its
// round trip goes through `EngineController::loadGame`'s `kMm8LiveActorsKey` side channel, which
// blindly restores whatever actor list the last save captured for the "current" map regardless of whether
// the underlying per-map `.ddm` delta decoded correctly - so it can't actually catch `createSaveData`
// writing that delta in the wrong (MM7-shaped) format. This test instead proves the real per-map delta
// round trip: save while a spawned actor is on the map, travel away to a second map (so the party is no
// longer "on" the saved map when it returns) and back, which exercises `OutdoorLocation::Load`'s own
// `pMapDeltas`-consulting path directly - independent of the load-time side channel entirely,
// since that only fires inside the test harness's `loadGame()` wrapper, not on an ordinary map transition.
//
// Note this asserts the marker actor's *existence and position* on return, not its `hp` - an ordinary map
// (re)entry unconditionally runs `Actor::InitializeActors()`, which resets `hp` to `monsterInfo.hp` for any
// actor that `CanAct()` (that reset is only skipped for a real save/load via
// `GAME_SETTINGS_LOADING_SAVEGAME_SKIP_RESPAWN`, see `SaveLoad.cpp`'s `loadGame`) - a pre-existing,
// unrelated engine behavior, not something this ticket's fix touches. Before this ticket's fix, a decode
// failure on the wrongly-shaped MM7 delta falls back to a fresh respawn from `games.lod`'s template, which
// doesn't have the marker actor at all - so its presence is still a fix-specific signal.
GAME_TEST(MM8, SaveFixture_LiveActorStateSurvivesMapRevisitAfterSave) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    MapId homeMapId = engine->_currentLoadedMapId;
    Vec3f spawnPos = pParty->pos + Vec3f(300, 0, 0);
    Actor *spawned = game.spawnMonster(spawnPos, MONSTER_TROLL_A);
    ASSERT_NE(spawned, nullptr);
    size_t actorCountBeforeSave = pActors.size();
    logPartyState("spawned marker actor (before save)");

    // Persists the current map's actor list into `pMapDeltas[homeMapDdm]` - the exact write path this
    // ticket fixes (previously always `OutdoorDelta_MM7`-shaped regardless of `gameType()`).
    Blob saved = game.saveGame();
    EXPECT_GT(saved.size(), 0u);

    // Leave to a second map, then return - forces a real re-read of `pMapDeltas[homeMapDdm]` via
    // `OutdoorLocation::Load`, not just a blind restore of whatever was last saved.
    game.teleportTo(MAP_MM8_RAVENSHORE, Vec3f(0, 0, 0), 0);
    game.tick(5);
    ASSERT_NE(engine->_currentLoadedMapId, homeMapId);

    game.teleportTo(homeMapId, pParty->pos, 0);
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, homeMapId);

    // A respawn-from-template fallback would reset the actor count back to the template's own (much
    // smaller) baseline, losing the marker actor - a real persisted-delta load keeps (at least) as many.
    EXPECT_GE(pActors.size(), actorCountBeforeSave);

    bool foundMarkerActor = false;
    for (const Actor &actor : pActors) {
        if (actor.monsterId == MONSTER_TROLL_A && (actor.pos - spawnPos).length() < 1.0f) {
            foundMarkerActor = true;
            break;
        }
    }
    EXPECT_TRUE(foundMarkerActor) << "Marker actor did not survive the real per-map `.ddm` delta round "
                                     "trip - createSaveData likely wrote it in the wrong (MM7) shape "
                                     "again, falling back to a fresh respawn on return.";
}

// indoor analogue of `SaveFixture_LiveActorStateSurvivesMapRevisitAfterSave` above - proves
// `IndoorLocation::Load`'s MM8 branch now consults `pMapDeltas` too (mirror of outdoor fix,
// previously it always read the pristine `games.lod` `.dlv` template and respawned unconditionally, see
// `Indoor.cpp`). Picks the first real, loadable `.blv` map the same way `MM8.IndoorEntry` does - which
// specific dungeon that is is a data fact, not an engine guarantee.
GAME_TEST(MM8, SaveFixture_IndoorLiveActorStateSurvivesMapRevisitAfterSave) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    MapId outdoorMapId = engine->_currentLoadedMapId;

    MapId indoorMapId = MAP_INVALID;
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const MapData &info = pMapTable->pInfos[map];
        if (!info.fileName.ends_with(".blv"))
            continue;

        game.teleportTo(map, Vec3f(0, 0, 0), 0);
        game.tick(1);
        if (pParty->pCharacters.size() == 0)
            continue; // Unsupported map, already tracked by MapLoadSmoke.

        indoorMapId = map;
        break;
    }
    ASSERT_NE(indoorMapId, MAP_INVALID) << "Expected at least one loadable MM8 .blv indoor map.";

    Vec3f spawnPos = pParty->pos + Vec3f(300, 0, 0);
    Actor *spawned = game.spawnMonster(spawnPos, MONSTER_TROLL_A);
    ASSERT_NE(spawned, nullptr);
    size_t actorCountBeforeSave = pActors.size();
    logPartyState("spawned marker actor in indoor map (before save)");

    // Persists the current map's actor list into `pMapDeltas[indoorMapDlv]` - the write path fixed.
    Blob saved = game.saveGame();
    EXPECT_GT(saved.size(), 0u);

    // Leave to a different (outdoor) map, then return - forces a real re-read of `pMapDeltas[indoorMapDlv]`
    // via `IndoorLocation::Load`, not just a blind restore of whatever was last saved.
    game.teleportTo(outdoorMapId, Vec3f(0, 0, 0), 0);
    game.tick(5);
    ASSERT_NE(engine->_currentLoadedMapId, indoorMapId);

    game.teleportTo(indoorMapId, spawnPos - Vec3f(300, 0, 0), 0);
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, indoorMapId);

    // A respawn-from-template fallback would reset the actor count back to the template's own (much
    // smaller) baseline, losing the marker actor - a real persisted-delta load keeps (at least) as many.
    EXPECT_GE(pActors.size(), actorCountBeforeSave);

    bool foundMarkerActor = false;
    for (const Actor &actor : pActors) {
        if (actor.monsterId == MONSTER_TROLL_A && (actor.pos - spawnPos).length() < 1.0f) {
            foundMarkerActor = true;
            break;
        }
    }
    EXPECT_TRUE(foundMarkerActor) << "Marker actor did not survive the real per-map `.dlv` delta round "
                                     "trip - IndoorLocation::Load likely still ignoring pMapDeltas, "
                                     "falling back to a fresh respawn on return.";
}
// Saves written by the fork itself during hand runs must keep loading on head.
GAME_TEST(MM8, SaveFixture_LoadFableStep537) {
    REQUIRE_MM8();

    test.loadGameFromTestData("mm8_save_fable_step537.dod");
    game.tick(2);

    int hp = 0;
    for (const Character &character : pParty->pCharacters)
        hp += character.health;
    EXPECT_EQ(hp, 169);
}

GAME_TEST(MM8, SaveFixture_LoadSteward1117Step575) {
    REQUIRE_MM8();

    test.loadGameFromTestData("mm8_save_steward_1117_step575.dod");

    EXPECT_EQ(pMapTable->pInfos[engine->_currentLoadedMapId].name, "Ravenshore");
    EXPECT_EQ(pParty->pCharacters[1].name, "Devlin Arcanus");
    EXPECT_TRUE(pParty->pCharacters[1].conditions.has(CONDITION_DISEASE_WEAK));
}

GAME_TEST(MM8, SaveFixture_LoadSteward1118Run11Step3) {
    REQUIRE_MM8();

    test.loadGameFromTestData("mm8_save_steward_1118_run11_step3.dod");

    EXPECT_EQ(pMapTable->pInfos[engine->_currentLoadedMapId].name, "Ravenshore");
    EXPECT_EQ(pParty->activeCharacterCount(), 4);
    EXPECT_EQ(pParty->pCharacters[0].name, "Viaas");
    EXPECT_EQ(pParty->GetGold(), 7244);
}

GAME_TEST(MM8, SaveFixture_LoadSteward1119Run29Step14) {
    REQUIRE_MM8();

    test.loadGameFromTestData("mm8_save_steward_1119_run29_step14.dod");

    EXPECT_EQ(pMapTable->pInfos[engine->_currentLoadedMapId].name, "Ravenshore");
    EXPECT_EQ(pParty->activeCharacterCount(), 4);
    EXPECT_EQ(pParty->pCharacters[1].name, "Devlin Arcanus");
    EXPECT_TRUE(pParty->pCharacters[1].conditions.has(CONDITION_DEAD));
    EXPECT_EQ(pParty->pCharacters[2].name, "Fredrick Talime");
    EXPECT_TRUE(pParty->pCharacters[2].conditions.has(CONDITION_DEAD));
}
