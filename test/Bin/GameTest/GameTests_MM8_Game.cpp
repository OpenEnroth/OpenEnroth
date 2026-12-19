#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <string_view>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <magic_enum.hpp>

#include "GameTestCommon.h"
#include "LodView.h"

#include "Testing/Extensions/FrameAssertions.h"
#include "Testing/Game/GameTest.h"
#include "Testing/Game/TraceGenerator.h"

#include "Arcomage/Arcomage.h"

#include "Engine/Evt/EvtVariables.h"
#include "Engine/AssetsManager.h"
#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Evt/Processor.h"
#include "Engine/GameType.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/OutdoorTerrain.h"
#include "Engine/Graphics/Renderer/NullRenderer.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Tables/MonsterTable.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/CharacterMM8Abilities.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/SaveLoad.h"
#include "Engine/Resources/ResourceManager.h"
#include "GUI/UI/UISpellbook.h"
#include "Engine/Data/AwardEnumFunctions.h"
#include "Engine/Data/TileData.h"
#include "Engine/Tables/RosterTable.h"
#include "Engine/Tables/TileTable.h"
#include "Engine/Objects/CombinedSkillValue.h"
#include "Engine/Spells/SpellEnums.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Snapshots/EntitySnapshots.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/Tables/QuestTable.h"
#include "Engine/Timer.h"
#include "Engine/Resources/LOD.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIButtonFrames.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UICredits.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UIPartyCreation.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UITransition.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"


#include "Library/FileSystem/Native/NativeFileSystem.h"
#include "Library/Geometry/Rect.h"
#include "Library/Image/ImageFunctions.h"
#include "Library/Image/Png.h"
#include "Library/LodFormats/LodFormats.h"
#include "Library/LodFormats/LodImage.h"
#include "Library/Logger/Logger.h"
#include "Library/Logger/LogSink.h"

#include "Utility/Segment.h"
#include "Utility/String/Join.h"
#include "Utility/String/Split.h"

// Mirrors UICharacter.cpp's `kMm8CharacterRecordDollBox`; that constant has internal linkage.
constexpr Recti kDollBox = {467, 22, 173, 345};
// Mirrors UIPartyCreation.cpp's `kMm8DollPreviewBox`.
constexpr Recti kPartyCreationDollBox = {454, 58, 171, 360};

/**
 * Pixels that changed between two frames, split by whether they lie inside a box.
 */
struct DollBoxChanges {
    int inside = 0;
    int outside = 0;
};

/**
 * Counts the pixels that differ between two frames, split by whether they lie inside a box.
 *
 * @param before                        Frame captured before the change.
 * @param after                         Frame captured after the change.
 * @param box                           Region the change is allowed to touch.
 * @param settled                       Second capture of the unchanged screen, or null. An outside-box pixel
 *                                      that already differs between `before` and `settled` is animation noise.
 * @return                              Changed pixel counts inside and outside `box`.
 */
static DollBoxChanges countDollBoxChanges(const RgbaImage &before, const RgbaImage &after, Recti box,
                                          const RgbaImage *settled = nullptr) {
    DollBoxChanges changes;
    for (int y = 0; y < before.height(); y++) {
        for (int x = 0; x < before.width(); x++) {
            if (before[{x, y}] == after[{x, y}])
                continue;
            if (box.contains({x, y}))
                changes.inside++;
            else if (!settled || before[{x, y}] == (*settled)[{x, y}])
                changes.outside++;
        }
    }
    return changes;
}

/**
 * Writes an image to a PNG file.
 *
 * @param path                          File to write, relative to the working directory.
 * @param image                         Image to encode.
 */
static void dumpPng(const std::string &path, RgbaImageView image) {
    Blob png = png::encode(image);
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
}

static GUIButton *findButtonById(std::string_view id) {
    for (GUIWindow *window : lWindowList)
        for (GUIButton *button : window->vButtons)
            if (button->id == id)
                return button;
    return nullptr;
}

// The first real MM8 encounter-category monster (`<name> A`), the same pick `GAME_TEST(MM8, Combat)` makes.
/**
 * Percentage of a sprite's opaque texels whose colour matches the frame at a position.
 *
 * Texels with alpha 0 are skipped, since they are deliberately not drawn and matching them would
 * only check whatever lies underneath. Texels that fall outside the frame count as unmatched.
 *
 * @param frame                         Full-screen capture to compare against.
 * @param sprite                        Sprite whose texels are compared.
 * @param pos                           Frame position of the sprite's top-left texel.
 * @param tolerance                     Largest RGB Euclidean distance that still matches. 0 means exact.
 * @return                              Matched share of the opaque texels, in percent. 0 if there are none.
 */
static double spriteMatchesFramePct(const RgbaImage &frame, Ptr<GraphicsImage> sprite, Pointi pos, double tolerance) {
    const RgbaImage &img = sprite->rgba();
    int matched = 0, total = 0;
    for (int y = 0; y < img.height(); y++) {
        for (int x = 0; x < img.width(); x++) {
            Color c = img[{x, y}];
            if (c.a == 0)
                continue;
            total++;
            int fx = pos.x + x, fy = pos.y + y;
            if (fx < 0 || fx >= frame.width() || fy < 0 || fy >= frame.height())
                continue;
            Color a = frame[{fx, fy}];
            double dr = static_cast<double>(a.r) - c.r, dg = static_cast<double>(a.g) - c.g, db = static_cast<double>(a.b) - c.b;
            if (std::sqrt(dr * dr + dg * dg + db * db) <= tolerance)
                matched++;
        }
    }
    return total > 0 ? 100.0 * matched / total : 0.0;
}

static MonsterId firstMm8EncounterMonsterId() {
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const MapData &info = pMapTable->pInfos[map];
        for (const MapEncounter &encounter : info.encounters) {
            MonsterId monsterId = monsterIdForMonsterTypeAndTier(encounter.monsterType, MONSTER_TIER_A); // Invalid if the map has no such encounter.
            if (monsterId != MONSTER_INVALID)
                return monsterId;
        }
    }
    return MONSTER_INVALID;
}

// MM8's Arcomage tavern set is its 11 real taverns (retail 2devents.txt type Tavern, named
// rows: houses 107 The Grog and Grub .. 117 Miho's Roadhouse; 118-127 are Placeholder rows), and winning at all of them
// sets QBits[174] ("Won all Arcomage games", read by ev597) - not MM7's 238. Unit-level: 10 wins preset, win hook for the 11th.
GAME_TEST(MM8, ArcomageAllTavernsSetsBit174) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    constexpr QuestBit championBit = static_cast<QuestBit>(174);
    ASSERT_EQ(allArcomageTaverns().size(), 11u);
    EXPECT_TRUE(isArcomageTavern(static_cast<HouseId>(107)));  // The Grog and Grub
    EXPECT_TRUE(isArcomageTavern(static_cast<HouseId>(117)));  // Miho's Roadhouse
    EXPECT_FALSE(isArcomageTavern(static_cast<HouseId>(118))); // Placeholder
    EXPECT_FALSE(isArcomageTavern(static_cast<HouseId>(120))); // Placeholder

    pParty->pArcomageWins.fill(false);
    pParty->_questBits.reset(championBit);
    pParty->_questBits.reset(QBIT_ARCOMAGE_CHAMPION);

    for (int h = 107; h < 117; h++) {
        RecordArcomageTavernWin(static_cast<HouseId>(h));
        EXPECT_FALSE(pParty->_questBits[championBit]) << "bit set early after house " << h;
    }
    RecordArcomageTavernWin(static_cast<HouseId>(117));
    EXPECT_TRUE(pParty->_questBits[championBit]);
    EXPECT_FALSE(pParty->_questBits[QBIT_ARCOMAGE_CHAMPION]); // MM7's number must not be set under MM8
}

// Boots to the main menu, creates a new party and enters the starting map
// (`startNewGame`, same "menu -> new game/party creation -> first map" path rung 1's `MM8.Smoke` covers) with the
// logger tapped (`LogHygieneScope`/`isLogHygieneAllowlisted`, GameTestCommon.h), then asserts none of the
// WARNING+ lines emitted along the way match a forbidden data-loss/missing-asset/unmapped-enum pattern outside
// the explicit, ticket-cited allowlist. This is the automated net that would have caught forbidden warnings
// that a live play-test caught, not the test suite. The same check is tapped
// into every `ScenarioReplay_*` GAME_TEST (GameTests_ScenarioReplay.cpp's `replayScenario()`) so gameplay
// past the boot window is covered too, not just menu/party-creation/first-map.
GAME_TEST(MM8, LogHygiene) {
    REQUIRE_MM8();

    LogHygieneScope logHygiene;

    game.startNewGame();
    game.tick(5);

    ASSERT_GT(pParty->pCharacters.size(), 0);

    std::vector<std::string> violations = logHygiene.violations();
    EXPECT_TRUE(violations.empty()) << "Forbidden log warnings/errors outside the allowlist:\n" << join(violations, '\n');
}

// Outdoor movement play-test - after `startNewGame()`, drive the party forward on the
// starting outdoor map and check it actually moves, headless & deterministic, with no crash/OOB.
//
// `isMapOutdoor`/`isMapIndoor` (MapEnumFunctions.h) are hardcoded to MM7's `MAP_EMERALD_ISLAND..MAP_SHOALS` id
// range (see the comment in `DoPrepareWorld`, Engine.cpp) and are always false for MM8's appended
// `MAP_MM8_*` ids - `DoPrepareWorld` and `MM8.IndoorDeltaRestore` above already work around this same gap via
// the real `.odm`/`.blv` filename extension from mapstats.txt, so this test does the same instead of asserting
// on a predicate that's known to misreport under MM8.
GAME_TEST(MM8, OutdoorMovement) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    MapId startMap = engine->_currentLoadedMapId;
    ASSERT_NE(startMap, MAP_INVALID);

    // MM8's new-game default (`starting_map` config, "out01.odm") resolves to `MAP_MM8_DAGGER_WOUND_ISLAND`
    // (mapstats.txt row 1, "Dagger Wound Island") - pin the concrete id/file for regression tracking.
    EXPECT_EQ(startMap, MAP_MM8_DAGGER_WOUND_ISLAND);
    const std::string &fileName = pMapTable->pInfos[startMap].fileName;
    EXPECT_EQ(fileName, "out01.odm");
    EXPECT_TRUE(fileName.ends_with(".odm")) << "Expected the MM8 starting map to be an outdoor .odm map, got '" << fileName << "'.";

    ASSERT_GT(pParty->pCharacters.size(), 0);
    Vec3f posBefore = pParty->pos;

    game.pressKey(PlatformKey::KEY_UP);
    game.tick(60);
    game.releaseKey(PlatformKey::KEY_UP);
    game.tick(2);

    // No crash/OOB and the party is still alive & on a valid map after the movement window.
    EXPECT_GT(pParty->pCharacters.size(), 0);
    ASSERT_NE(engine->_currentLoadedMapId, MAP_INVALID);

    Vec3f posAfter = pParty->pos;
    float horizontalDelta = (posAfter.xy() - posBefore.xy()).length();
    EXPECT_GT(horizontalDelta, 100.0f) << "Expected the party to move a non-trivial distance forward - "
        << "before (" << posBefore.x << ", " << posBefore.y << "), after (" << posAfter.x << ", " << posAfter.y << ").";
}

// `OutdoorTerrain::heightByPos` used to `assert(lpos >= 0 && lpos < 512)`/
// `assert(rpos >= 0 && rpos < 512)` unconditionally on a slope tile - a crash found live near the Naga Vault
// stair, root-caused to a non-finite
// (NaN/Inf) actor position reaching it; the exact call site that hands a bad position in couldn't be pinned
// within budget, so this exercises the real `ODM_GetFloorLevel` call path (`pOutdoor->pTerrain.heightByPos`,
// same as `Outdoor.cpp`'s own production callers) against a real loaded MM8 outdoor map/terrain, rather than
// only the synthetic-blob unit test (`OutdoorLocationMM8.HeightByPosOnNonFinitePositionDoesNotCrash`) already
// covering the interpolation math in isolation.
GAME_TEST(MM8, HeightByPosOnNonFinitePositionDoesNotCrash) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    // MM8's new-game default (see `OutdoorMovement` above) is an outdoor `.odm` map - confirm that's still
    // true so `pOutdoor->pTerrain` below is exercising a real loaded terrain, not an empty placeholder.
    MapId currentMap = engine->_currentLoadedMapId;
    ASSERT_NE(currentMap, MAP_INVALID);
    ASSERT_TRUE(pMapTable->pInfos[currentMap].fileName.ends_with(".odm"));
    ASSERT_NE(pOutdoor, nullptr);

    float nan = std::numeric_limits<float>::quiet_NaN();
    float inf = std::numeric_limits<float>::infinity();
    Vec3f basePos = pParty->pos;

    EXPECT_TRUE(std::isfinite(pOutdoor->pTerrain.heightByPos(Vec3f(nan, basePos.y, basePos.z))));
    EXPECT_TRUE(std::isfinite(pOutdoor->pTerrain.heightByPos(Vec3f(basePos.x, nan, basePos.z))));
    EXPECT_TRUE(std::isfinite(pOutdoor->pTerrain.heightByPos(Vec3f(nan, nan, basePos.z))));
    EXPECT_TRUE(std::isfinite(pOutdoor->pTerrain.heightByPos(Vec3f(inf, basePos.y, basePos.z))));
    EXPECT_TRUE(std::isfinite(pOutdoor->pTerrain.heightByPos(Vec3f(basePos.x, -inf, basePos.z))));

    // No crash from any of the above, and the game is still alive - tick to prove the engine kept running.
    game.tick(1);
    EXPECT_GT(pParty->pCharacters.size(), 0);
}

// The starting map's S'ton guard dialogue (out01.evt:500, a daily `EVENT_OnTimer` at
// 10am, game starts at 9am) used to auto-open within the very first second of `startNewGame()`
// regardless of party position - `registerTimerTriggers()` fell back to an unconditional "fire
// immediately" sentinel for a never-before-visited map's daily timer instead of waiting for its
// own scripted time of day, same as a revisit already correctly does. Proves both halves: no
// auto-open near t=0 (the party can move freely from the first frame), and the timer still fires
// for real once the game clock actually reaches 10am (not permanently broken by the fix) - with
// no spatial gate anywhere in the event's own bytecode, "walking near S'ton" in the original is
// coincidental timing (he's stationed along the natural spawn->village route), not a proximity
// check this engine needs to reimplement.
GAME_TEST(MM8, StonIntroDialogueTimeGated) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    EXPECT_NE(current_screen_type, SCREEN_NPC_DIALOGUE)
        << "S'ton's dialogue auto-opened within the first few frames of a new game - the party "
           "should be able to move freely instead.";

    const int step = 100;
    const int maxTicks = 2000;
    int ticksElapsed = 0;
    while (current_screen_type != SCREEN_NPC_DIALOGUE && ticksElapsed < maxTicks) {
        game.tick(step);
        ticksElapsed += step;
    }
    ASSERT_EQ(current_screen_type, SCREEN_NPC_DIALOGUE)
        << "S'ton's dialogue never opened within " << maxTicks << " ticks - the fix shouldn't have "
           "broken the timer's own recurring firing.";

    NPCData *speakingNPC = getNPCData(speakingNpcId);
    ASSERT_TRUE(speakingNPC);
    EXPECT_EQ(speakingNPC->name, "S'ton");

    CivilTime firedAt = pParty->GetPlayingTime().toCivilTime();
    EXPECT_EQ(firedAt.hour, 10) << "Expected S'ton's dialogue to fire once the game clock reaches "
                                    "its own scripted 10am, not before.";
}

// Indoor entry play-test - proves the party can genuinely enter a real MM8 dungeon
// (not just teleport to the void origin like `MapLoadSmoke`/`IndoorDeltaRestore` do), with the indoor BSP/
// geometry actually deserialized, and that a movement step inside doesn't crash/OOB - the indoor analogue of
// rung 2's `MM8.OutdoorMovement`.
//
// Picks the first real, loadable `.blv` map by iterating `MAP_FIRST_MM8..MAP_LAST_MM8` rather than hardcoding a
// raw enum ordinal - which specific dungeon that turns out to be is a data fact, not an engine guarantee (see
// `IndoorDeltaRestore` above for the same reasoning).
GAME_TEST(MM8, IndoorEntry) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    MapId indoorMap = MAP_INVALID;
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const MapData &info = pMapTable->pInfos[map];
        if (!info.fileName.ends_with(".blv"))
            continue;

        game.teleportTo(map, Vec3f(0, 0, 0), 0);
        game.tick(1);
        if (pParty->pCharacters.size() == 0)
            continue; // Unsupported map, already tracked by MapLoadSmoke.

        indoorMap = map;
        break;
    }
    ASSERT_NE(indoorMap, MAP_INVALID) << "Expected at least one loadable MM8 .blv indoor map.";

    // Genuinely inside that indoor map: current map matches, it's really a `.blv`, party alive, and the indoor
    // BSP/geometry was actually deserialized (not R5d/ the empty placeholder).
    EXPECT_EQ(engine->_currentLoadedMapId, indoorMap);
    EXPECT_TRUE(pMapTable->pInfos[indoorMap].fileName.ends_with(".blv"));
    ASSERT_GT(pParty->pCharacters.size(), 0);
    ASSERT_GT(pIndoor->faces.size(), 0u) << "Expected the indoor BSP/geometry to be loaded, not an empty placeholder.";

    // Drive a movement step inside - no crash/OOB expected. Indoor collision against a wall may legitimately
    // block movement, so unlike `OutdoorMovement` the position delta isn't asserted; "still alive, still on the
    // same indoor map" is the load-bearing check - this test isn't about combat/fall survival, whatever hostile
    // or hazard happens to sit at this map's (0,0,0) origin. With `canActCount` now bounded to
    // `activeCharacterCount()`, a solo level-1 champion dropped at an arbitrary origin can be a real
    // party wipe here, which used to be masked by the (also now-fixed) invisible placeholder slots. Isolate with
    // `debug.NoDamage`, the same idiom this file already uses for incidental-combat isolation elsewhere.
    engine->config->debug.NoDamage.setValue(true);
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(60);
    game.releaseKey(PlatformKey::KEY_UP);
    game.tick(2);
    engine->config->debug.NoDamage.setValue(false);

    EXPECT_GT(pParty->pCharacters.size(), 0);
    EXPECT_EQ(engine->_currentLoadedMapId, indoorMap);
}

// Combat play-test - spawns a real MM8 monster next to the party and drives melee
// attacks through the real `KEY_A` input path (`Character::_42ECB5_CharacterAttacksActor`, the same handler a
// live keypress goes through), then checks the monster actually took damage/died while the party survived - the
// combat analogue of rung 2/3's movement/entry checks above.
//
// MM8's monster roster (`dmonlist.bin`) differs from MM7's, so the spawned monster can't be a hardcoded MM7
// `MONSTER_*` ordinal - resolve one from a real MM8 map's encounter-category name instead, the same
// `GetMonsterIDByName(name + " A")` idiom `DataValidator` below already proves resolves for every MM8 map.
GAME_TEST(MM8, Combat) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_GT(pParty->pCharacters.size(), 0);

    MonsterId monsterId = MONSTER_INVALID;
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const MapData &info = pMapTable->pInfos[map];
        for (const MapEncounter &encounter : info.encounters) {
            monsterId = monsterIdForMonsterTypeAndTier(encounter.monsterType, MONSTER_TIER_A); // Invalid if the map has no such encounter.
            if (monsterId != MONSTER_INVALID)
                break;
        }
        if (monsterId != MONSTER_INVALID)
            break;
    }
    ASSERT_NE(monsterId, MONSTER_INVALID) << "Expected at least one real MM8 encounter-category monster name to resolve.";

    // `KEY_A`'s target resolution (`_42ECB5_CharacterAttacksActor`) picks the closest actor in the keyboard-pick
    // billboard list, which only contains actors in front of the party's camera - so face the party down +X
    // (`_viewYaw = 0`, "0 is positive X" per Party.h) and spawn along that same axis, within the 407.2 melee-range
    // threshold so `KEY_A` reliably swings melee instead of falling back to a bow/wand ranged attack. `ac = 0`
    // removes the to-hit RNG factor, same as `VampireLifedrain`/`DragonBreathAttack` above - the damage itself
    // still goes through real combat math.
    pParty->_viewYaw = 0;
    Actor *monster = game.spawnMonster(pParty->pos + Vec3f(200, 0, 0), monsterId);
    monster->moveSpeed = 1; // Stay in melee range.
    monster->monsterInfo.ac = 0;
    game.tick(2);

    int startingHp = monster->hp;
    ASSERT_GT(startingHp, 0);

    bool damaged = false;
    for (int attempt = 0; attempt < 100 && !damaged; attempt++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick(10);

        if (monster->hp < startingHp || monster->aiState == AIState::Dying || monster->aiState == AIState::Dead)
            damaged = true;
    }
    EXPECT_TRUE(damaged) << "Expected the spawned monster to take damage or die from melee attacks. "
        << "Starting hp=" << startingHp << ", current hp=" << monster->hp
        << ", aiState=" << std::to_underlying(monster->aiState);

    ASSERT_GT(pParty->pCharacters.size(), 0);
    bool partyAlive = false;
    for (Character &character : pParty->pCharacters) {
        if (character.health > 0 && !character.conditions.has(CONDITION_DEAD))
            partyAlive = true;
    }
    EXPECT_TRUE(partyAlive) << "Expected at least one party character to still be alive after combat.";
}

// Interactive MM8 char-create wiring - boots to the party-creation screen, picks one of the 7
// startable MM8 race-classes via the real UIPartyCreation button (not just whatever `Party::Reset()` defaulted
// to), and checks the resulting party is MM8-bounded & sane. This exercises the per-frame StatTable /
// skill-availability / HP-SP / class-name reads that used to be MM7-only-bounded `IndexedArray`s (no OOB read
// on any frame the char-create screen is open), and that a party can actually be created & the screen renders.
GAME_TEST(MM8, CharCreate) {
    REQUIRE_MM8();

    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_PARTY_CREATION);

    // Bounded to a literal 4, not raw `pCharacters` (grown to 5 for party-
    // capacity) - `Party::Reset()`'s MM8 branch only ever pre-populates slots 0-3 (see its own
    // comment), the 5th slot stays an untouched, empty placeholder until something actually
    // recruits into it, which hasn't happened yet at char-creation time.
    for (int i = 0; i < 4; i++) {
        Character &character = pParty->pCharacters[i];
        EXPECT_TRUE(isMm8Class(character.classType));
        EXPECT_TRUE(isMm8Race(character.GetRace()));
        EXPECT_GT(character.GetMaxHealth(), 0);
        // Name/stats/doll/backdrop all come from the same `Character` object (no separate roster
        // index for the visible champion), so the one place they can actually desync is a stray write to a
        // single field - `experience` is exactly that: `ChangeClass()` (an MM7 promotion helper reused here to
        // pick the starting race-class) used to leave every fresh MM8 character at a random MM7 catch-up XP
        // value (251-350) instead of the real MM8 default of 0.
        EXPECT_EQ(character.experience, 0u) << "A freshly created MM8 character should start at 0 experience, not MM7's promotion catch-up XP.";
    }

    // The real MM8 char-create default is Haleyther the Knight (project data
    // default-character.png) - lock in `Party::Reset()`'s own default race-class so a future regression that
    // desyncs it (e.g. reintroducing Minotaur/Necromancer/etc. into slot 0) is caught here.
    EXPECT_EQ(pParty->pCharacters[0].classType, mm8BaseClassForRace(RACE_MM8_KNIGHT));

    // Pick a different MM8 race-class for character 0 via the real UI button - exercises `ChangeClass` for a
    // class the default party didn't already have, so this isn't just re-checking `Party::Reset()`'s defaults.
    // Real MM8 has no dedicated race-select button grid - cycling the Portrait arrow determines
    // race/class instead (see `UIPartyCreation.cpp`'s `kMm8DollPreviewBox` comment). Specifically target
    // Necromancer (not just "any different class") since the Dark-magic check below needs it - click the
    // Portrait-next arrow until it comes around (at most one full 20-portrait cycle).
    Character &changedCharacter = pParty->pCharacters[0];
    Class necromancerClass = mm8BaseClassForRace(RACE_MM8_NECROMANCER);
    for (int i = 0; i < 20 && changedCharacter.classType != necromancerClass; ++i) {
        game.pressGuiButton("PartyCreation_PortraitNext");
        game.tick(2);
    }
    ASSERT_EQ(changedCharacter.classType, necromancerClass) << "Couldn't cycle the Portrait arrow onto the Necromancer race-class.";
    EXPECT_TRUE(isMm8Race(changedCharacter.GetRace()));
    EXPECT_GT(changedCharacter.GetMaxHealth(), 0);
    // Cycling the Portrait arrow re-triggers `ChangeClass` (see `ChangeClassForCurrentFaceMm8`) just
    // like `Party::Reset()`'s own initial pick above - same regression, same fix, same check.
    EXPECT_EQ(changedCharacter.experience, 0u) << "Cycling the Portrait arrow shouldn't grant MM7 promotion catch-up XP either.";

    // `ChangeClass` (triggered by the button above) only auto-activates the new class' PRIMARY skills, wiping
    // whatever was active before - pick a couple more AVAILABLE ones for character 0, same as a player clicking
    // skill slots, so `PlayerCreation_Choose4Skills` (required for OK below) stays satisfied.
    Race newRace = mm8RaceForClass(changedCharacter.classType);
    int skillsToActivate = 4;
    for (Skill skill : allVisibleSkills()) {
        if (changedCharacter.pActiveSkills[skill])
            --skillsToActivate;
    }
    for (Skill skill : allVisibleSkills()) {
        if (skillsToActivate == 0)
            break;
        if (mm8StartingSkillAffinity(newRace, skill) == SKILL_AFFINITY_AVAILABLE) {
            changedCharacter.pActiveSkills[skill] = CombinedSkillValue::novice();
            --skillsToActivate;
        }
    }

    // Cycling the Portrait arrow above calls `SetInitialStats()`, which resets character 0's
    // attributes to race-base values, same as it always has for MM7 - so unlike the old direct
    // class-select button (which bypassed this entirely), the Bonus Pool now needs manually spending
    // via the new per-row spinners before OK will accept, exactly as a real player would have to.
    // Spread clicks across all 7 rows (round-robin), not just row 0 (Might) - a single
    // attribute can hit its race cap before the whole pool drains (real MM8 requires spreading points
    // across attributes too), which a Might-only click loop can't express.
    for (int i = 0; i < 200 && CharacterCreation_GetUnspentAttributePointCount() != 0; ++i) {
        int row = (i / 2) % 7;
        game.pressGuiButton(fmt::format("PartyCreation_Attr{}_{}", CharacterCreation_GetUnspentAttributePointCount() > 0 ? "Plus" : "Minus", row));
        game.tick(1);
    }
    ASSERT_EQ(CharacterCreation_GetUnspentAttributePointCount(), 0) << "Couldn't spend the Bonus Pool down to 0 via the attribute spinners.";

    game.pressGuiButton("PartyCreation_OK");
    game.skipLoadingScreen();
    game.tick(2);

    EXPECT_GT(pParty->pCharacters.size(), 0);
    // Bounded to activeCharacterCount() (1, the solo champion), not the literal 4
    // used above pre-finalize - the finalize step (`PartyCreationUI_LoopInternal()`) now only heals/
    // equips the real active party, leaving slots 1-4 as inert (0 hp) unrecruited placeholders
    // instead of the pre-fix behavior of healing all 4 raw slots regardless of recruitment.
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &character = pParty->pCharacters[i];
        EXPECT_TRUE(isMm8Class(character.classType));
        EXPECT_GT(character.health, 0);
    }
    for (size_t i = pParty->activeCharacterCount(); i < pParty->pCharacters.size(); i++) {
        EXPECT_TRUE(pParty->pCharacters[i].IsDead()) << "unrecruited placeholder slot " << i << " must be inert after party creation finalizes.";
    }

    // Character 0 was switched to the Necromancer (Dark magic primary) above - check it actually
    // received its starting Dark spellbook/spell instead of silently getting neither (the MM7-inherited
    // SKILL_LIGHT/SKILL_DARK switch cases used to just log an error and grant nothing).
    EXPECT_TRUE(changedCharacter.inventory.find(ITEM_SPELLBOOK_TOXIC_CLOUD));
    EXPECT_TRUE(changedCharacter.bHaveSpell[SPELL_DARK_REANIMATE]);
}

// `ItemTable::startingItemForSkill` is the runtime (skill -> item) lookup that replaced the finalize
// loop's hardcoded `ItemId` constants (which resolved to wrong-category items under MM8's `items.txt` row
// order, e.g. `ITEM_DAGGER` was an endgame "Archangel Broadsword"). Checks it directly, for every equipment
// skill it's used for, against the real MM8 item data - no UI needed, since the bug was purely in item
// selection, not in the switch-statement dispatch (already covered by `MM8.CharCreate`/`CharCreateControls`).
GAME_TEST(MM8, CharCreateStartingItemForSkill) {
    REQUIRE_MM8();

    static const std::vector<std::pair<Skill, ItemType>> kWeaponAndArmorSkills = {
        {SKILL_STAFF, ITEM_TYPE_INVALID},   // ITEM_TYPE_INVALID marker below means "any weapon type".
        {SKILL_SWORD, ITEM_TYPE_INVALID},
        {SKILL_DAGGER, ITEM_TYPE_INVALID},
        {SKILL_AXE, ITEM_TYPE_INVALID},
        {SKILL_SPEAR, ITEM_TYPE_INVALID},
        {SKILL_BOW, ITEM_TYPE_BOW},
        {SKILL_MACE, ITEM_TYPE_INVALID},
        {SKILL_SHIELD, ITEM_TYPE_SHIELD},
        {SKILL_LEATHER, ITEM_TYPE_ARMOUR},
        {SKILL_CHAIN, ITEM_TYPE_ARMOUR},
        {SKILL_PLATE, ITEM_TYPE_ARMOUR},
        {SKILL_DODGE, ITEM_TYPE_BOOTS},
        {SKILL_UNARMED, ITEM_TYPE_GAUNTLETS},
    };

    for (auto [skill, expectedType] : kWeaponAndArmorSkills) {
        ItemId itemId = pItemTable->startingItemForSkill(skill);
        ASSERT_NE(itemId, ITEM_NULL) << "No starting item found for skill " << static_cast<int>(std::to_underlying(skill));

        Item item(itemId);
        if (expectedType == ITEM_TYPE_INVALID) {
            EXPECT_EQ(item.skill(), skill) << "Item " << pItemTable->items[itemId].name << " granted for skill "
                                            << static_cast<int>(std::to_underlying(skill)) << " doesn't carry that skill itself.";
            EXPECT_TRUE(item.isWeapon()) << "Item " << pItemTable->items[itemId].name << " granted for weapon skill "
                                          << static_cast<int>(std::to_underlying(skill)) << " isn't a weapon (type=" << std::to_underlying(item.type()) << ").";
        } else {
            // SKILL_DODGE/SKILL_UNARMED items aren't tagged with that skill (they're SKILL_MISC, like any
            // other generic wearable) - identified by item type instead, see `startingItemForSkill`.
            EXPECT_EQ(item.type(), expectedType) << "Item " << pItemTable->items[itemId].name << " granted for skill "
                                                  << static_cast<int>(std::to_underlying(skill)) << " has the wrong item type.";
        }
    }
}

// End-to-end regression check for the worst case from the ticket - a class with the Dagger skill
// available at character creation (Necromancer, per `Class Starting Skills.txt`) used to be granted a free
// "Archangel Broadsword" (`ITEM_DAGGER`'s old MM7-derived value, an endgame two-handed weapon) instead of a
// real starting dagger. Also covers Leather (granted a Mace under the old bug) in the same run.
GAME_TEST(MM8, CharCreateStartingItemGrant) {
    REQUIRE_MM8();

    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_PARTY_CREATION);

    // Same technique as `MM8.CharCreate`: cycle the Portrait arrow onto the Necromancer race-class.
    Character &changedCharacter = pParty->pCharacters[0];
    Class necromancerClass = mm8BaseClassForRace(RACE_MM8_NECROMANCER);
    for (int i = 0; i < 20 && changedCharacter.classType != necromancerClass; ++i) {
        game.pressGuiButton("PartyCreation_PortraitNext");
        game.tick(2);
    }
    ASSERT_EQ(changedCharacter.classType, necromancerClass) << "Couldn't cycle the Portrait arrow onto the Necromancer race-class.";

    // `ChangeClass` auto-activates Necromancer's 2 forced (F) skills (Staff, Dark) - deterministically add its
    // 2 Dagger/Leather available (C) skills (see `Class Starting Skills.txt`) to reach the required 4.
    changedCharacter.pActiveSkills[SKILL_DAGGER] = CombinedSkillValue::novice();
    changedCharacter.pActiveSkills[SKILL_LEATHER] = CombinedSkillValue::novice();
    ASSERT_TRUE(PlayerCreation_Choose4Skills()) << "Necromancer doesn't have exactly 4 active skills after forcing Dagger+Leather.";

    for (int i = 0; i < 200 && CharacterCreation_GetUnspentAttributePointCount() != 0; ++i) {
        int row = (i / 2) % 7;
        game.pressGuiButton(fmt::format("PartyCreation_Attr{}_{}", CharacterCreation_GetUnspentAttributePointCount() > 0 ? "Plus" : "Minus", row));
        game.tick(1);
    }
    ASSERT_EQ(CharacterCreation_GetUnspentAttributePointCount(), 0) << "Couldn't spend the Bonus Pool down to 0 via the attribute spinners.";

    game.pressGuiButton("PartyCreation_OK");
    game.skipLoadingScreen();
    game.tick(2);

    InventoryEntry daggerEntry;
    InventoryEntry leatherEntry;
    for (InventoryEntry entry : changedCharacter.inventory.entries()) {
        if (entry->skill() == SKILL_DAGGER)
            daggerEntry = entry;
        if (entry->skill() == SKILL_LEATHER)
            leatherEntry = entry;
    }

    ASSERT_TRUE(daggerEntry) << "Necromancer wasn't granted any item with SKILL_DAGGER.";
    EXPECT_TRUE(daggerEntry->isWeapon()) << "Granted Dagger-skill item " << pItemTable->items[daggerEntry->itemId].name << " isn't a weapon.";
    EXPECT_NE(daggerEntry->type(), ITEM_TYPE_TWO_HANDED) << "Granted Dagger-skill item " << pItemTable->items[daggerEntry->itemId].name
                                                          << " is a two-handed weapon - regression to the old wrong-category grant.";

    ASSERT_TRUE(leatherEntry) << "Necromancer wasn't granted any item with SKILL_LEATHER.";
    EXPECT_EQ(leatherEntry->type(), ITEM_TYPE_ARMOUR) << "Granted Leather-skill item " << pItemTable->items[leatherEntry->itemId].name
                                                       << " isn't armor - regression to the old wrong-category grant.";
}

// Functional-parity verification of the char-create controls `MM8.CharCreate` above doesn't already
// exercise - Voice cycling, the Default (revert-to-default-voice) button, Clear (re-roll), Cancel (abandon to
// main menu without creating a party), the exact default character, and the documented
// re-roll-name-on-reopen behavior.
GAME_TEST(MM8, CharCreateControls) {
    REQUIRE_MM8();

    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_PARTY_CREATION);

    Character &character = pParty->pCharacters[0];

    // (5) Default character regression: a randomly-named female Knight with a fixed portrait &
    // attribute spread - asserted BEFORE touching any control below, so a future regression in `Party::Reset()`'s
    // generator (out of scope for THIS ticket to fix - see its "Out of scope" section) trips here first instead
    // of silently invalidating the Clear/re-open assertions further down, which assume this exact baseline.
    EXPECT_EQ(character.classType, mm8BaseClassForRace(RACE_MM8_KNIGHT));
    EXPECT_EQ(character.uSex, SEX_FEMALE);
    EXPECT_EQ(character.uCurrentFace, 1);
    EXPECT_EQ(character._stats[ATTRIBUTE_MIGHT], 18);
    EXPECT_EQ(character._stats[ATTRIBUTE_INTELLIGENCE], 9);
    EXPECT_EQ(character._stats[ATTRIBUTE_PERSONALITY], 9);
    EXPECT_EQ(character._stats[ATTRIBUTE_ENDURANCE], 15);
    EXPECT_EQ(character._stats[ATTRIBUTE_ACCURACY], 15);
    EXPECT_EQ(character._stats[ATTRIBUTE_SPEED], 15);
    EXPECT_EQ(character._stats[ATTRIBUTE_LUCK], 11);
    EXPECT_EQ(CharacterCreation_GetUnspentAttributePointCount(), 0) << "Expected the default party to open with the Bonus Pool already fully spent.";
    std::string firstOpenName = character.name;

    // (1) Voice cycling: `PartyCreation_VoiceNext` (`UIMSG_PlayerCreation_VoiceNext`) got a real drivable `id` in
    // (unlike `PartyCreation_Portrait{Prev,Next}`
    // right next to them)
    Sex voiceSexBefore = character.GetSexByVoice();
    int voiceIdBefore = character.uVoiceID;
    Class classBeforeVoice = character.classType;
    uint8_t faceBeforeVoice = character.uCurrentFace;
    game.pressGuiButton("PartyCreation_VoiceNext");
    game.tick(2);
    EXPECT_NE(character.uVoiceID, voiceIdBefore) << "Expected Voice-Next to change the character's voice.";
    EXPECT_EQ(character.GetSexByVoice(), voiceSexBefore) << "Expected voice cycling to stay within the same voice-sex family.";
    EXPECT_EQ(character.classType, classBeforeVoice) << "Expected voice cycling to leave race/class untouched.";
    EXPECT_EQ(character.uCurrentFace, faceBeforeVoice) << "Expected voice cycling to leave the portrait untouched.";
    EXPECT_GT(character.GetMaxHealth(), 0) << "Expected voice cycling not to corrupt character state.";

    // (2) Default button (`UIMSG_PlayerCreationVoiceDefaultMm8`): reverts voice back in sync with the currently
    // selected portrait (`uVoiceID = uCurrentFace`) - real MM8 ships one default voice per portrait, there's no
    // separate per-race default table. `PartyCreation_VoiceDefault` also got a real `id`.
    ASSERT_NE(character.uVoiceID, character.uCurrentFace) << "Voice-Next above should have desynced voice from the portrait already.";
    game.pressGuiButton("PartyCreation_VoiceDefault");
    game.tick(2);
    EXPECT_EQ(character.uVoiceID, character.uCurrentFace) << "Expected the Default button to revert voice to match the current portrait.";

    // (3) Clear (`PartyCreation_Clear` -> `UIMSG_PlayerCreationClickReset` -> `pParty->Reset()`): re-rolls the
    // whole party back to its just-opened defaults, same baseline as the default character asserted above -
    // switch race/class via Portrait-cycle first (mirrors `MM8.CharCreate`'s technique) so Clear has something
    // real to undo.
    Class necromancerClass = mm8BaseClassForRace(RACE_MM8_NECROMANCER);
    for (int i = 0; i < 20 && character.classType != necromancerClass; ++i) {
        game.pressGuiButton("PartyCreation_PortraitNext");
        game.tick(2);
    }
    ASSERT_EQ(character.classType, necromancerClass) << "Couldn't cycle onto the Necromancer race-class to give Clear something to undo.";
    game.pressGuiButton("PartyCreation_Clear");
    game.tick(2);
    EXPECT_EQ(character.classType, mm8BaseClassForRace(RACE_MM8_KNIGHT)) << "Expected Clear to reset race/class back to the default Knight.";
    EXPECT_EQ(character.uCurrentFace, 1) << "Expected Clear to reset the portrait back to the default.";
    EXPECT_EQ(character._stats[ATTRIBUTE_MIGHT], 18) << "Expected Clear to reset attributes back to the default spread.";
    EXPECT_EQ(CharacterCreation_GetUnspentAttributePointCount(), 0) << "Expected Clear to leave the Bonus Pool fully spent again, same as a fresh open.";

    // (4) Cancel (`PartyCreation_Cancel` -> `UIMSG_PlayerCreationClickCancelMm8`): exits to the main menu without
    // ever starting a game/loading a map - distinct from Clear (dev note: "behaves like Escape,
    // abandon character creation, not like Reset/Clear").
    MapId mapBeforeCancel = engine->_currentLoadedMapId;
    game.pressGuiButton("PartyCreation_Cancel");
    game.tick(2);
    EXPECT_EQ(GetCurrentMenuID(), MENU_MAIN) << "Expected Cancel to return to the main menu.";
    EXPECT_NE(current_screen_type, SCREEN_PARTY_CREATION) << "Expected Cancel to leave the party-creation screen.";
    EXPECT_EQ(engine->_currentLoadedMapId, mapBeforeCancel) << "Expected Cancel not to trigger any map load - no party should have been created.";

    // (6) Re-open: the screen re-rolls the default character's name every time it's (re)opened,
    // portrait/class/stats stay fixed. Negligible false-failure chance: this is the 3rd independent
    // `RandomizeName()` draw since `firstOpenName` was captured (Clear above already re-rolled it once) from
    // `pNPCStats->pNPCNames[SEX_FEMALE]`, which has dozens of entries.
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_PARTY_CREATION);
    EXPECT_NE(pParty->pCharacters[0].name, firstOpenName) << "Expected the default character's name to re-randomize on re-open.";
    EXPECT_EQ(pParty->pCharacters[0].classType, mm8BaseClassForRace(RACE_MM8_KNIGHT)) << "Expected the portrait/class to stay the fixed default across re-opens.";
}

// Foundational spike for the char-create Visual Oracle epic - establishes the
// EXACT set of Create-Character portrait variants (do not assume 20, measure it) and, for each,
// the body-sprite-derived doll pose class (the "class A"/"class B" 2-pose finding). This is
// a regression net: if a future change to the FacePrev/FaceNext modulo arithmetic (`UIPartyCreation.cpp`)
// ever widened the cycle onto the recruit-only pc21/pc22 (Minotaur classes C/D), or broke the even/odd
// pcNN <-> pose-class mapping verified only against the default pc02, this test trips.
GAME_TEST(MM8, CharCreateVariantRegistry) {
    REQUIRE_MM8();

    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_PARTY_CREATION);

    Character &character = pParty->pCharacters[0];

    // Icons.lod ships `pcNNbod`/`pcNNlhd`/`pcNNrhd` per portrait (1-indexed `pcNN`, 0-indexed
    // `uCurrentFace`) - same lookup `UIPartyCreation.cpp`'s `ConstructMm8Controls` uses to populate
    // `ui_partycreation_doll_body`, reimplemented here via the public AssetsManager API rather than
    // reaching into that TU's file-local globals.
    auto bodySpriteIfExists = [](uint8_t faceIndex) -> std::shared_ptr<GraphicsImage> {
        std::string name = fmt::format("pc{:02}bod", faceIndex + 1);
        return assets->hasIconsLodEntry(name) ? assets->getImage_Alpha(name) : std::shared_ptr<GraphicsImage>();
    };

    struct Variant {
        uint8_t faceIndex;
        Race race;
        Class classType;
        int voiceId;
        int bodyWidth;
        int bodyHeight;
        char poseClass;
        std::string name;
    };
    std::vector<Variant> variants;

    uint8_t startFace = character.uCurrentFace;
    uint8_t face = startFace;
    int steps = 0;
    constexpr int kMaxSteps = 30; // Comfortably above the 20 grounded fact - a safety net against an infinite loop, not an assumption about the answer.
    do {
        Variant v;
        v.faceIndex = character.uCurrentFace;
        v.race = character.GetRace();
        v.classType = character.classType;
        v.voiceId = character.uVoiceID;
        v.name = character.name;

        std::shared_ptr<GraphicsImage> body = bodySpriteIfExists(v.faceIndex);
        ASSERT_NE(body, nullptr) << "No pc" << fmt::format("{:02}", v.faceIndex + 1) << "bod sprite - expected one for every reachable portrait.";
        v.bodyWidth = body->width();
        v.bodyHeight = body->height();
        // Class A ~83x297 (even pcNN), class B ~131x320 (odd pcNN) - the two classes differ
        // enough in width (83 vs 131) that a simple midpoint split is unambiguous.
        v.poseClass = (v.bodyWidth < 107) ? 'A' : 'B';
        variants.push_back(v);

        EXPECT_TRUE(isMm8Race(v.race)) << "pc" << fmt::format("{:02}", v.faceIndex + 1) << " resolved to a non-MM8 race.";
        EXPECT_TRUE(isMm8Class(v.classType)) << "pc" << fmt::format("{:02}", v.faceIndex + 1) << " resolved to a non-MM8 class.";
        // The per-portrait default voice is `uVoiceID = uCurrentFace`.
        EXPECT_EQ(v.voiceId, v.faceIndex) << "pc" << fmt::format("{:02}", v.faceIndex + 1) << "'s default voice id should equal its own portrait index.";
        // the comment mapping: even pcNN (pc02/04/.../20) -> class A, odd pcNN (pc01/03/.../19) -> class B.
        char expectedPoseClass = ((v.faceIndex + 1) % 2 == 0) ? 'A' : 'B';
        EXPECT_EQ(v.poseClass, expectedPoseClass) << "pc" << fmt::format("{:02}", v.faceIndex + 1)
            << " diverges the even/odd pose-class mapping (measured " << v.bodyWidth << "x" << v.bodyHeight << ").";
        // `pc07` (Vampire) used to sample the literal garbage name "*end" (a `pcnames.txt` per-column
        // end-of-list marker leaking into the female name pool) - assert it (and any other variant) never does.
        EXPECT_NE(v.name, "*end") << "pc" << fmt::format("{:02}", v.faceIndex + 1) << " sampled the garbage sentinel name \"*end\".";

        game.pressGuiButton("PartyCreation_PortraitNext");
        game.tick(2);
        face = character.uCurrentFace;
        ++steps;
    } while (face != startFace && steps < kMaxSteps);

    ASSERT_LT(steps, kMaxSteps) << "Portrait cycle did not return to the starting variant within " << kMaxSteps << " steps - possibly broken cycle arithmetic.";
    ASSERT_EQ(steps, 20) << "Measured Portrait cycle length was " << steps << ", expected 20 (pc01-pc20).";
    for (const Variant &v : variants)
        EXPECT_LT(v.faceIndex, 20) << "pc21/pc22 (Minotaur classes C/D, recruit-only) must not be reachable via the char-create Portrait cycle.";

    // Belt-and-suspenders check directly against the real, live-loaded name pools (not just the
    // synthetic fixture in `NPCTable_ut.cpp`) - no entry in either sex's pool should ever be the sentinel.
    EXPECT_FALSE(std::ranges::contains(pNPCStats->pNPCNames[SEX_MALE], "*end")) << "Male name pool contains the garbage sentinel \"*end\".";
    EXPECT_FALSE(std::ranges::contains(pNPCStats->pNPCNames[SEX_FEMALE], "*end")) << "Female name pool contains the garbage sentinel \"*end\".";
}

// Race-gated skill/mastery availability rules. `skillMaxMasteryPerClass` (the table trainer/
// skill-up UI reads from) is bounded to MM7's classes, so this is the crash net for MM8's real classes reading
// it through every frame the character/trainer screens can be open - exercises `skillMaxMasteryForClass` for
// a live MM8 party (not just the unit-level `mm8SkillMaxMastery` table lookup) and checks the results are
// self-consistent with the character's actual starting skills.
GAME_TEST(MM8, SkillMasteryAvailability) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    ASSERT_GT(pParty->pCharacters.size(), 0);
    // Same literal-4 bound as MM8.CharCreate above - `Party::Reset()`'s MM8
    // branch only ever pre-populates slots 0-3; the grown 5th slot stays an untouched, empty
    // placeholder (classType defaults to MM7's CLASS_KNIGHT, which fails isMm8Class()) until
    // something recruits into it.
    for (int i = 0; i < 4; i++) {
        Character &character = pParty->pCharacters[i];
        ASSERT_TRUE(isMm8Class(character.classType));

        for (Skill skill : allVisibleSkills()) {
            Mastery maxMastery = skillMaxMasteryForClass(character.classType, skill);
            EXPECT_GE(maxMastery, MASTERY_NONE);
            EXPECT_LE(maxMastery, MASTERY_GRANDMASTER);
            EXPECT_EQ(maxMastery, mm8SkillMaxMastery(character.classType, skill));

            // A character can't have started with (or been given) a skill their class can't ever learn.
            if (character.pActiveSkills[skill])
                EXPECT_NE(maxMastery, MASTERY_NONE) << "Class #" << std::to_underlying(character.classType)
                    << " has active skill #" << std::to_underlying(skill) << " it can't learn.";
        }
    }
}

// Locks in `listShopLearnableSkills()`'s selection rule against both live-original canon
// datapoints (True Mettle weapon shop, `project data`; The Tannery
// armor shop, `project data`) - a plain Standard+Special item-class union
// over-reported an extra "Spear" for True Mettle; the real list caps at
// `kMm8MaxLearnableSkillsPerShop` (3) entries, in Standard-then-Special column order. Drives the
// exact same `enterHouse()` + `createHouseUI()` + `selectProprietorDialogueOption()` path the
// scenario-replay driver's `click-world`/`dialog-choice` verbs use (GameTests_ScenarioReplay.cpp),
// not a hand-rolled shortcut.
GAME_TEST(MM8, ShopLearnSkillsSelection) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    // The starting map's intro NPC dialogue (S'ton) only triggers at its real
    // scripted time (10am, the game starts at 9am) instead of firing immediately - this dismiss is
    // now a harmless backstop (same as `applyPrecondition("new-game-default-char")` in
    // GameTests_ScenarioReplay.cpp) in case it's ever open here for some other reason, else it
    // would still be the active window when `enterHouse()`/`createHouseUI()` run below.
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    // CreateHouseUI() now forces a couple of drawWorld()/drawHUD() redraw passes of its
    // own, which touch GL - that must run on the game thread (see project notes).
    bool enteredWeaponShop = false;
    game.runGameRoutine([&] {
        enteredWeaponShop = enterHouse(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
        if (enteredWeaponShop)
            createHouseUI(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
    });
    ASSERT_TRUE(enteredWeaponShop) << "True Mettle should be open at new-game start time.";
    game.tick(5);
    ASSERT_TRUE(window_SpeakInHouse);
    selectProprietorDialogueOption(DIALOGUE_LEARN_SKILLS);
    game.tick(5);
    EXPECT_EQ(window_SpeakInHouse->listDialogueOptions(),
              (std::vector<DialogueId>{DIALOGUE_LEARN_AXE, DIALOGUE_LEARN_MACE, DIALOGUE_LEARN_STAFF}))
        << "True Mettle should teach exactly Axe, Mace, Staff (canon) - not the raw Standard+Special "
           "union's extra Spear.";

    // Leave via two real Escapes (Learn Skills -> Main -> actually closed, `houseDialogPressEscape()`)
    // before entering a second house - `GUIWindow_House`'s destructor clears the shared `houseNpcs`
    // global, and `enterHouse()` repopulates it for the NEXT house before `createHouseUI()` destroys
    // the OLD window, so entering a second shop without properly leaving the first stomps the new
    // house's own NPC roster with an empty one.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(5);
    ASSERT_FALSE(window_SpeakInHouse) << "Should have left True Mettle before entering The Tannery.";

    bool enteredArmorShop = false;
    game.runGameRoutine([&] {
        enteredArmorShop = enterHouse(HOUSE_ARMOR_SHOP_EMERALD_ISLAND);
        if (enteredArmorShop)
            createHouseUI(HOUSE_ARMOR_SHOP_EMERALD_ISLAND);
    });
    ASSERT_TRUE(enteredArmorShop) << "The Tannery should be open at new-game start time.";
    game.tick(5);
    ASSERT_TRUE(window_SpeakInHouse);
    selectProprietorDialogueOption(DIALOGUE_LEARN_SKILLS);
    game.tick(5);
    EXPECT_EQ(window_SpeakInHouse->listDialogueOptions(), (std::vector<DialogueId>{DIALOGUE_LEARN_SHIELD}))
        << "The Tannery should teach exactly Shield (canon) - Leather is already known by the default character.";
}

// Selecting another member inside a weapon shop aborted the engine in drawOptions when that member's
// main menu had a different row count than the one the buttons were built for.
GAME_TEST(MM8, ShopMainMenuFollowsSelectedMember) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    ASSERT_TRUE(pParty->recruitRoster(4));
    ASSERT_TRUE(pParty->recruitRoster(34));
    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
        if (entered)
            createHouseUI(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
    });
    ASSERT_TRUE(entered);
    game.tick(5);
    ASSERT_TRUE(window_SpeakInHouse);

    // A member who already knows everything the shop teaches gets a menu without Learn Skills.
    for (Skill skill : {SKILL_SWORD, SKILL_DAGGER, SKILL_AXE, SKILL_SPEAR, SKILL_BOW, SKILL_MACE, SKILL_STAFF})
        pParty->pCharacters[1].pActiveSkills[skill] = CombinedSkillValue(1, MASTERY_NOVICE);
    std::vector<size_t> rowCounts;
    for (int i = 0; i < pParty->activeCharacterCount(); ++i) {
        pParty->setActiveCharacterIndex(i);
        game.tick(2);
        ASSERT_TRUE(window_SpeakInHouse);
        EXPECT_EQ(pDialogueWindow->pNumPresenceButton, window_SpeakInHouse->listDialogueOptions().size()) << "member " << i;
        rowCounts.push_back(window_SpeakInHouse->listDialogueOptions().size());
    }
    EXPECT_NE(*std::min_element(rowCounts.begin(), rowCounts.end()), *std::max_element(rowCounts.begin(), rowCounts.end()))
        << "the default party must have members with different row counts for this test to guard anything.";
}

// House id 139 ("Cures and Curses", Dagger Wound Island's only magic-guild-family
// building) carries the real MM8 `Type` string "Elemental Guild" (plural), which had no
// `houseTypeMap` entry - `initializeHouses` silently fell back to `HOUSE_TYPE_MERCENARY_GUILD`
// and this building never became a working `GUIWindow_MagicGuild`. Also covers the downstream
// "combined guild" dispatch gap `generateSpellBooksForGuild()`'s own comment flagged but never
// implemented: `listDialogueOptions()`/`generateSpellBooksForGuild()` used to index several
// `IndexedArray`s (`learnableMagicSkillDialogue`, `guildSpellsMastery`, `itemAmountInShop`, ...)
// that only ever covered the single-school HOUSE_TYPE_FIRE_GUILD..HOUSE_TYPE_DARK_GUILD range,
// which is undefined behavior for HOUSE_TYPE_ELEMENTAL_GUILD/HOUSE_TYPE_SELF_GUILD.
GAME_TEST(MM8, MagicGuildElementalHouseType) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    // Harmless backstop, see ShopLearnSkillsSelection's comment above.
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    ASSERT_EQ(houseTable[HouseId(139)].uType, HOUSE_TYPE_ELEMENTAL_GUILD)
        << "\"Cures and Curses\" should resolve to a real combined-guild house type, not silently "
           "fall back to HOUSE_TYPE_MERCENARY_GUILD.";

    // CreateHouseUI() now forces a couple of drawWorld()/drawHUD() redraw passes of its
    // own, which touch GL - that must run on the game thread (see project notes).
    bool enteredGuild = false;
    game.runGameRoutine([&] {
        enteredGuild = enterHouse(HouseId(139));
        if (enteredGuild)
            createHouseUI(HouseId(139));
    });
    ASSERT_TRUE(enteredGuild);
    game.tick(5);
    ASSERT_TRUE(window_SpeakInHouse);
    EXPECT_EQ(window_SpeakInHouse->buildingType(), HOUSE_TYPE_ELEMENTAL_GUILD);

    // Not a guild member yet - listDialogueOptions() must still return a real (non-crashing)
    // option list even before membership is granted (mainDialogue() is what actually gates on
    // membership, at draw time).
    EXPECT_EQ(window_SpeakInHouse->listDialogueOptions(),
              (std::vector<DialogueId>{DIALOGUE_GUILD_BUY_BOOKS, DIALOGUE_LEARN_FIRE, DIALOGUE_LEARN_AIR,
                                        DIALOGUE_LEARN_WATER, DIALOGUE_LEARN_EARTH, DIALOGUE_LEARN_LEARNING}));

    // Grant membership directly (Class 1 fork-only shortcut - no live guild-recruiter NPC
    // dialogue reachable from a headless test) and exercise the real spellbook-shop generation
    // path end to end via a real dialogue-option click. Rebuild the dialogue buttons right away -
    // the `game.tick(5)` above already ran `mainDialogue()`'s non-member branch once, which zeroes
    // `pDialogueWindow->pNumPresenceButton` and would otherwise make `selectProprietorDialogueOption`
    // below silently a no-op.
    pParty->activeCharacter()._achievedAwardsBits.set(AWARD_MEMBERSHIP_ELEMENTAL_GUILD);
    window_SpeakInHouse->reinitDialogueWindow();
    window_SpeakInHouse->initializeProprietorDialogue();
    game.tick(5);
    selectProprietorDialogueOption(DIALOGUE_GUILD_BUY_BOOKS);
    game.tick(5);

    int spellbookCount = 0;
    for (const Item &item : pParty->spellBooksInGuilds[HouseId(139)]) {
        if (item.itemId == ITEM_NULL)
            continue;
        ++spellbookCount;
        EXPECT_TRUE(isSpellbook(item.itemId)) << "Generated item #" << std::to_underlying(item.itemId)
            << " isn't a spellbook.";
    }
    EXPECT_GT(spellbookCount, 0) << "Elemental Guild's shelf should have real spellbooks in stock.";
}

// House ids 185/186/188/189/190 ("The Adventurer's Inn") carry their own display name in
// the real MM8 `2dEvents.txt`'s Type column instead of "Tavern" - `initializeHouses` silently fell
// back to `HOUSE_TYPE_MERCENARY_GUILD` (an unimplemented MM6-legacy stub full of `assert(false)`s and
// an unpopulated `word_4F0754` lookup table), which SIGABRTs on `IndexedBitset::checkIndex` the moment
// `houseSpecificDialogue()` draws - reachable from a completely fresh game with a single real house
// click, no fork-only shortcut involved. `Data/Tables/House Movies.txt` confirms this is the same
// asset family as ordinary taverns (video "inn", alongside "ltavern"/"detavern"/etc., all otherwise
// labelled "Tavern").
GAME_TEST(MM8, MercenaryGuildHouseTypeAdventurersInn) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    // Harmless backstop, see ShopLearnSkillsSelection's comment above.
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    ASSERT_EQ(houseTable[HouseId(185)].uType, HOUSE_TYPE_TAVERN)
        << "\"The Adventurer's Inn\" should resolve to a real HOUSE_TYPE_TAVERN, not silently fall "
           "back to HOUSE_TYPE_MERCENARY_GUILD.";

    // CreateHouseUI() now forces a couple of drawWorld()/drawHUD() redraw passes of its
    // own, which touch GL - that must run on the game thread (see project notes).
    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(HouseId(185));
        if (entered)
            createHouseUI(HouseId(185));
    });
    ASSERT_TRUE(entered);
    // This is the actual repro: the sole "Placeholder" proprietor auto-selects `currentHouseNpc`,
    // so the very next draw tick reaches `houseDialogManager()` -> `houseSpecificDialogue()` without
    // any further click - pre-fix, this is exactly where the real SIGABRT fired.
    game.tick(5);
    ASSERT_TRUE(window_SpeakInHouse);
    EXPECT_EQ(window_SpeakInHouse->buildingType(), HOUSE_TYPE_TAVERN)
        << "the data table mapping is unaffected by the dedicated Inn screen class.";
    // House 185 is a generic Adventurer's Inn, which
    // now opens straight into its own screen-29 portrait list (GUIWindow_AdventurersInn) instead of
    // GUIWindow_Tavern's Rest/Food/LearnSkills/Arcomage dialogue - no retail dialogue option leads
    // there at all, so the option list is empty.
    EXPECT_EQ(window_SpeakInHouse->listDialogueOptions(), (std::vector<DialogueId>{}));
}

// Real MM8 gives "The Adventurer's Inn" houses a `fPriceMultiplier`
// of 1.5 - the same small scale MM8 uses for ship fares on this shared column, not the 6-60
// "quality tier" scale every genuinely-named MM8 tavern uses. MM7's `buyFoodDialogue` refuses to
// sell once `GetFood() >= fPriceMultiplier`, so with the default new-game party's 7 food, buying
// food here was a permanent no-op ("Your packs are already full!" from turn one). `PriceCalculator`
// now floors the food quantity/price for these specific houses (`HouseData::isGenericAdventurersInn`,
// set from the raw `Type` string, not a per-house-id list).
//
// The Rest/Food/LearnSkills/Arcomage `GUIWindow_Tavern` dialogue this test used to drive
// the purchase through is no longer reachable at these houses at all - they now open straight into
// their own screen-29 portrait list (`GUIWindow_AdventurersInn`, no retail dialogue
// option ever led to a purchase here either). This keeps the still-relevant regression coverage -
// the formula itself must stay floored for this house's odd 1.5 `fPriceMultiplier` scale - without
// driving a UI path that no longer exists.
GAME_TEST(MM8, TavernBuyFoodWorksAtGenericAdventurersInn) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    const HouseData &house = houseTable[HouseId(185)];
    ASSERT_TRUE(house.isGenericAdventurersInn)
        << "House 185 should be detected as a generic \"The Adventurer's Inn\" from its real Type string.";

    int foodDays = PriceCalculator::tavernFoodDaysForHouse(house);
    ASSERT_LT(pParty->GetFood(), foodDays)
        << "Test assumes the default new-game food (7) is below the fill amount - otherwise this "
           "would only reproduce the un-fixed \"packs already full\" no-op, not the fix.";

    int roomPrice = PriceCalculator::tavernRoomCostForPlayer(&pParty->activeCharacter(), house);
    EXPECT_EQ(roomPrice, 1) << "Room price is already plausible for this house.";

    int foodPrice = PriceCalculator::tavernFoodCostForPlayer(&pParty->activeCharacter(), house);
    EXPECT_GT(foodPrice, 0) << "The floored food price must still be a real, nonzero cost.";
}

// The Adventurer's Inn UI - retail's own separate exe screen 29
// - not a `GUIWindow_Tavern` dialogue option. Drives the whole activate/swap/dismiss
// flow through the new `UIMSG_InnClick*` messages, never calling `Party::activateFromInn()`/
// `swapWithInn`/`dismissRoster` directly - those are I1's already-proven ops (covered by
// `MM8.PartyInnOps`); this test proves the screen wires them up correctly.
GAME_TEST(MM8, InnUISwapAndDismiss) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    // Fill the party to the retail cap (5) and overflow a 5th recruit (id 3) to the bench - the
    // same setup the MM8.PartyInnOps test uses.
    ASSERT_TRUE(pParty->recruitRoster(4));
    ASSERT_TRUE(pParty->recruitRoster(34));
    ASSERT_TRUE(pParty->activateFromInn(1)); // Devlin already waits on the bench from a new game.
    ASSERT_TRUE(pParty->recruitRoster(2));
    ASSERT_EQ(pParty->activeCharacterCount(), 5);
    ASSERT_FALSE(pParty->recruitRoster(3)) << "a full party's 5th recruit should overflow to the Inn.";
    ASSERT_TRUE(pParty->mm8Roster.isInInn(3));

    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(HouseId(185));
        if (entered)
            createHouseUI(HouseId(185));
    });
    ASSERT_TRUE(entered);
    // A few ticks after the click are needed before the new screen's state is stable to assert against.
    game.tick(8);
    ASSERT_TRUE(window_SpeakInHouse);
    EXPECT_EQ(window_SpeakInHouse->buildingType(), HOUSE_TYPE_TAVERN);

    int listedBench = pParty->mm8Roster.innCount();
    int listedActive = pParty->activeCharacterCount() - 1; // Slots 1..4 only - the champion (slot 0) is never listed.
    MM_INFO("[InnUI] house={} screen=inn listed_bench={} listed_active={} champion_listed=0",
                 std::to_underlying(HouseId(185)), listedBench, listedActive);
    ASSERT_EQ(listedBench, 2); // Elsbeth (7, seated at new game) and the overflowed 3.
    ASSERT_EQ(listedActive, 4);

    auto logAction = [](std::string_view action) {
        const std::string &status = engine->_statusBar->lastEvent();
        MM_INFO("[InnUI] action={} active={} inn={} status={}", action, pParty->activeCharacterCount(),
                     pParty->mm8Roster.innCount(), status.empty() ? "none" : status);
    };

    // action=swap: the party is full (5), so clicking the bench portrait (3) only arms the swap -
    // the following click on an active portrait (34) completes it via Party::swapWithInn().
    engine->_statusBar->clearEvent();
    engine->_messageQueue->addMessageCurrentFrame(UIMSG_InnClickBenchPortrait, 3, 0);
    game.tick(2);
    EXPECT_TRUE(pParty->mm8Roster.isInInn(3)) << "a full party's bench click must only arm the swap, not activate.";
    engine->_messageQueue->addMessageCurrentFrame(UIMSG_InnClickActivePortrait, 34, 0);
    game.tick(2);
    EXPECT_TRUE(pParty->isRosterInParty(3));
    EXPECT_TRUE(pParty->mm8Roster.isInInn(34));
    logAction("swap");

    // action=dismiss1/dismiss2: two clicks on the same active companion (3) - the first shows the
    // 738 confirm and changes nothing, the second actually benches them.
    engine->_statusBar->clearEvent();
    engine->_messageQueue->addMessageCurrentFrame(UIMSG_InnClickDismiss, 3, 0);
    game.tick(2);
    EXPECT_TRUE(pParty->isRosterInParty(3)) << "the first Dismiss click must only confirm, not bench.";
    EXPECT_EQ(engine->_statusBar->lastEvent(),
              localization->str(LSTR_CLICK_THE_DISMISS_BUTTON_AGAIN_TO_DISMISS_THIS_CHARACTER));
    logAction("dismiss1");

    engine->_statusBar->clearEvent(); // Second click sets no new status text - isolate it from the first click's.
    engine->_messageQueue->addMessageCurrentFrame(UIMSG_InnClickDismiss, 3, 0);
    game.tick(2);
    EXPECT_FALSE(pParty->isRosterInParty(3));
    EXPECT_TRUE(pParty->mm8Roster.isInInn(3));
    logAction("dismiss2");

    // Turn-based mode: a Dismiss click is refused outright with 740 - no two-click confirm, since
    // the action never happens anyway (Party::dismissRoster itself refuses). Companion
    // 1 is still active throughout (never swapped/dismissed above).
    ASSERT_TRUE(pParty->isRosterInParty(1));
    pParty->bTurnBasedModeOn = true;
    int innBeforeTurnBased = pParty->mm8Roster.innCount();
    engine->_statusBar->clearEvent();
    engine->_messageQueue->addMessageCurrentFrame(UIMSG_InnClickDismiss, 1, 0);
    game.tick(2);
    pParty->bTurnBasedModeOn = false;
    EXPECT_TRUE(pParty->isRosterInParty(1)) << "turn-based mode must refuse the dismiss.";
    EXPECT_EQ(pParty->mm8Roster.innCount(), innBeforeTurnBased);
    EXPECT_EQ(engine->_statusBar->lastEvent(), localization->str(LSTR_YOU_CANNOT_DISMISS_A_CHARACTER_IN_TURN_BASED_MODE));
    logAction("dismiss_turnbased");
}

// control: an ordinary MM8 tavern (not a generic Adventurer's Inn) must keep its normal
// Rest/Food/LearnSkills/Arcomage dialogue - the Inn's screen-29 routing (gated on
// `HouseData::isGenericAdventurersInn`) must not leak onto it.
GAME_TEST(MM8, InnUIControlOrdinaryTavernUnaffected) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    HouseId ordinaryTavernId = HOUSE_INVALID;
    for (int i = std::to_underlying(HOUSE_FIRST); i <= std::to_underlying(HOUSE_LAST); i++) {
        HouseId id = static_cast<HouseId>(i);
        // GUIWindow_Tavern::listDialogueOptions() special-cases id 107 (HOUSE_TAVERN_EMERALD_ISLAND,
        // an MM6-only id numerically reused here) by dropping Arcomage - skip it, this control is
        // about the Inn's own routing, not that pre-existing quirk.
        if (id == HOUSE_TAVERN_EMERALD_ISLAND) {
            continue;
        }
        const HouseData &house = houseTable[id];
        if (house.uType == HOUSE_TYPE_TAVERN && !house.isGenericAdventurersInn && !house.name.empty()) {
            ordinaryTavernId = id;
            break;
        }
    }
    ASSERT_NE(ordinaryTavernId, HOUSE_INVALID) << "Expected at least one real, non-Inn MM8 tavern.";

    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(ordinaryTavernId);
        if (entered)
            createHouseUI(ordinaryTavernId);
    });
    ASSERT_TRUE(entered);
    game.tick(8);
    ASSERT_TRUE(window_SpeakInHouse);
    EXPECT_EQ(window_SpeakInHouse->buildingType(), HOUSE_TYPE_TAVERN);

    std::vector<DialogueId> options = window_SpeakInHouse->listDialogueOptions();
    MM_INFO("[InnUI] house={} screen=tavern options={}", std::to_underlying(ordinaryTavernId), options.size());
    EXPECT_EQ(options, (std::vector<DialogueId>{DIALOGUE_TAVERN_REST, DIALOGUE_TAVERN_BUY_FOOD, DIALOGUE_LEARN_SKILLS,
                                                DIALOGUE_TAVERN_ARCOMAGE_MAIN}));
}

// Loads every MM8 map headless and asserts no crash - the map-load smoke net this
// ticket exists to deliver. All maps' `.evt`/text data load fine (that only needs
// `ResourceManager::eventsData`), and since both the outdoor `.odm` (14 maps) and indoor `.blv`
// (47 maps) binary snapshot formats are reverse-engineered, so all 61 Jadame maps load. Keeps an
// explicit, counted inventory of any still-unsupported maps so a regression (or a partial fix) changes this
// number and fails the test, instead of silently drifting.
GAME_TEST(MM8, MapLoadSmoke) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    std::vector<std::string> unsupportedMaps;
    int mapsLoaded = 0;
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const std::string &fileName = pMapTable->pInfos[map].fileName;

        game.teleportTo(map, Vec3f(0, 0, 0), 0);
        game.tick(1);
        if (pParty->pCharacters.size() == 0) {
            unsupportedMaps.push_back(fileName);
            continue;
        }
        mapsLoaded++;
    }

    EXPECT_EQ(mapsLoaded, 61);
    // Update this count (and drop entries from `unsupportedMaps` above) as further map format support lands -
    // don't just bump the number without actually loading the map.
    EXPECT_EQ(unsupportedMaps.size(), 0u) << "Unsupported maps: " << join(unsupportedMaps, ',');
}

// Every monster/item/NPC/quest reference in MM8's data tables resolves - no dangling ids. Modeled
// after real dangling-reference risks found in the engine's own lookup code (e.g. `SpawnEncounter`'s unchecked
// `pMonsterTable->monsters[monsterDescID]` and `Character::CheckQuestBits`' documented "values coming from
// scripts should be bound-checked" TODO), not synthetic checks.
GAME_TEST(MM8, DataValidator) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    // NPC house/profession references (npcdata.txt -> 2dEvents.txt's houseTable / npcprof.txt's professions).
    std::vector<std::string> badNpcRefs;
    for (int i = 1; i < static_cast<int>(pNPCStats->pOriginalNPCData.size()); i++) {
        const NPCData &npc = pNPCStats->pOriginalNPCData[i];
        if (npc.name.empty())
            continue; // Unused slot.

        if (npc.house != HOUSE_INVALID && !houseTable.indices().contains(npc.house))
            badNpcRefs.push_back(fmt::format("NPC #{} '{}': dangling house id {}", i, npc.name, std::to_underlying(npc.house)));

        if (npc.profession != NPC_PROFESSION_NONE &&
            (!pNPCStats->pProfessions.indices().contains(npc.profession) || pNPCStats->pProfessions[npc.profession].pBenefits.empty()))
            badNpcRefs.push_back(fmt::format("NPC #{} '{}': dangling profession id {}", i, npc.name, std::to_underlying(npc.profession)));
    }
    EXPECT_TRUE(badNpcRefs.empty()) << join(badNpcRefs, '\n');

    // Monster encounter-category references (mapstats.txt's encounter{1,2,3}MonsterInternalName -> dmonlist.bin).
    // `SpawnEncounter` (Actor.cpp) always looks up the " A"/" B"/" C" variant, never the bare category name.
    std::vector<std::string> badMonsterRefs;
    // `MapData` keeps only the species of an encounter, so the names are read from mapstats.txt again.
    Blob mapStatsText = engine->resources()->eventsText("MapStats.txt");
    std::map<std::string, std::array<std::string_view, 30>> mapStatsRowsByFile;
    for (std::string_view line : split(mapStatsText.str()).by("\r\n").drop(3).skip("")) {
        std::array<std::string_view, 30> tokens = split(line).by('\t');
        std::string fileName(tokens[2]);
        std::transform(fileName.begin(), fileName.end(), fileName.begin(), [](unsigned char c) { return std::tolower(c); });
        mapStatsRowsByFile[fileName] = tokens;
    }
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const MapData &info = pMapTable->pInfos[map];
        auto row = mapStatsRowsByFile.find(info.fileName);
        if (row == mapStatsRowsByFile.end())
            continue;
        for (int column : {16, 20, 24}) {
            std::string name(row->second[column]);
            std::erase(name, '"');
            if (name.empty() || name[0] == '0') // "0" marks "no encounter category" in mapstats.txt.
                continue;
            if (pMonsterTable->GetMonsterIDByName(name + " A") == MONSTER_INVALID)
                badMonsterRefs.push_back(fmt::format("Map '{}': dangling encounter monster name '{}'", info.fileName, name));
        }
    }
    EXPECT_TRUE(badMonsterRefs.empty()) << join(badMonsterRefs, '\n');

    // Item table completeness (items.txt/stditems.txt/spcitems.txt -> ItemTable::items). `ItemData::type`/`skill`
    // are documented as "never invalid for items in the game" (ItemData.h) - verify that holds for MM8's items.
    std::vector<std::string> badItems;
    for (ItemId id : pItemTable->items.indices()) {
        const ItemData &item = pItemTable->items[id];
        if (item.name.empty() || item.type == ITEM_TYPE_INVALID || item.skill == SKILL_INVALID)
            badItems.push_back(fmt::format("Item #{}: incomplete data (name='{}', type={}, skill={})",
                                            std::to_underlying(id), item.name, std::to_underlying(item.type), std::to_underlying(item.skill)));
    }
    EXPECT_TRUE(badItems.empty()) << join(badItems, '\n');

    // Quest bit references from every evt script (global.evt + all 61 local per-map .evt files - loading these
    // doesn't depend on the indoor `.blv` gap above, see MapLoadSmoke). `Character::CheckQuestBits`
    // (VAR_QBits_QuestsDone) casts the raw script value straight to `QuestBit` with a standing TODO that it
    // should be bound-checked - this is that check, run against MM8's real scripts.
    std::vector<std::string> badQuestRefs;
    auto checkQuestBitsIn = [&](std::string_view label, EvtProgram &program) {
        for (EvtOpcode opcode : {EVENT_Compare, EVENT_Add, EVENT_Subtract, EVENT_Set}) {
            for (const EventTrigger &trigger : program.enumerateTriggers(opcode)) {
                const EvtInstruction &ir = program.instruction(trigger.eventId, trigger.eventStep);
                if (ir.data.variable_descr.type != VAR_QBits_QuestsDone)
                    continue;

                auto bit = static_cast<QuestBit>(ir.data.variable_descr.value);
                if (bit < QBIT_FIRST || bit > QBIT_LAST)
                    badQuestRefs.push_back(fmt::format("{} event {}:{}: out-of-range quest bit {}", label, trigger.eventId, trigger.eventStep, ir.data.variable_descr.value));
            }
        }
    };
    checkQuestBitsIn("global.evt", engine->_globalEventMap);
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const std::string &fileName = pMapTable->pInfos[map].fileName;
        std::string evtFileName = fmt::format("{}.evt", fileName.substr(0, fileName.size() - 4));
        EvtProgram localProgram = EvtProgram::load(engine->resources()->eventsData(evtFileName));
        checkQuestBitsIn(evtFileName, localProgram);
    }
    EXPECT_TRUE(badQuestRefs.empty()) << join(badQuestRefs, '\n');
}

// Promotion-quest class advancement. Drives `Character::SetVariable`'s `VAR_Class` case exactly
// the way a real promotion-quest `.evt` script does - `global.evt`'s Knight-promotion event, for example,
// compares `VAR_Class` against raw id 4 (Knight) then sets it to raw id 5 (Champion); every one of MM8's 8
// promotion quests follows this compare-then-set shape (see `mm8ClassFromRawId`'s doc comment). Also asserts the
// promoted class's benefits this ticket is scoped to: R6f's skill/mastery unlock and R6b's `className()`.
GAME_TEST(MM8, Promotion) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    Character &character = pParty->pCharacters[0];
    Class baseClass = character.classType;
    ASSERT_TRUE(isMm8BaseClass(baseClass));

    Race race = mm8RaceForClass(baseClass);
    Class promotedClass = mm8PromotedClassForRace(race);

    // Before promotion: the character is still eligible for the base-class raw-id compare a quest-giver's evt
    // script would use as its promotion precondition, and not yet for the promoted one.
    EXPECT_TRUE(compareEvtVariable(character, VAR_Class, mm8RawIdForClass(baseClass)));
    EXPECT_FALSE(compareEvtVariable(character, VAR_Class, mm8RawIdForClass(promotedClass)));

    // Before promotion: at least one skill is capped below grandmaster.
    Skill gmSkill = SKILL_INVALID;
    for (Skill skill : allVisibleSkills()) {
        if (skillMaxMasteryForClass(promotedClass, skill) == MASTERY_GRANDMASTER &&
            skillMaxMasteryForClass(baseClass, skill) < MASTERY_GRANDMASTER) {
            gmSkill = skill;
            break;
        }
    }
    ASSERT_NE(gmSkill, SKILL_INVALID) << "Expected at least one skill gm-capped only after promotion.";
    EXPECT_LT(skillMaxMasteryForClass(character.classType, gmSkill), MASTERY_GRANDMASTER);

    // Complete the promotion quest: a real quest-giver's evt script would call this same `SetVariable(VAR_Class,
    // <raw id>)` on success.
    setEvtVariable(character, VAR_Class, mm8RawIdForClass(promotedClass));

    EXPECT_EQ(character.classType, promotedClass);
    EXPECT_FALSE(compareEvtVariable(character, VAR_Class, mm8RawIdForClass(baseClass)));
    EXPECT_TRUE(compareEvtVariable(character, VAR_Class, mm8RawIdForClass(promotedClass)));

    // After promotion: the class name changes and the previously-capped skill can now reach grandmaster.
    EXPECT_EQ(localization->className(character.classType), mm8ClassName(promotedClass));
    EXPECT_NE(localization->className(character.classType), localization->className(baseClass));
    EXPECT_EQ(skillMaxMasteryForClass(character.classType, gmSkill), MASTERY_GRANDMASTER);

    // And the promoted class's tier advances (training cost scaling).
    EXPECT_EQ(classTierForClass(baseClass), 1);
    EXPECT_EQ(classTierForClass(character.classType), 2);
}

// MM8 Troll race innate ability - Trolls slowly regain hp every regen tick (see
// `mm8TrollRegenerationHpPerTick` in CharacterMM8Abilities.h for the sourced rate, and
// `RegeneratePartyHealthMana` in Engine.cpp for the GameType/Race-gated hook), following R6c's pattern.
GAME_TEST(MM8, TrollRegeneration) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    Character &character = pParty->pCharacters[0];
    character.classType = CLASS_MM8_TROLL;
    ASSERT_EQ(character.GetRace(), RACE_MM8_TROLL);
    character.health = 1;
    character.conditions.reset(CONDITION_UNCONSCIOUS);

    // Rewind the last-regenerated timestamp so at least one 5-minute regen tick has elapsed, then run the same
    // per-tick regen pass the real game loop calls every frame.
    pParty->last_regenerated = pParty->GetPlayingTime() - Duration::fromMinutes(10);
    RegeneratePartyHealthMana();

    EXPECT_GT(character.health, 1) << "Troll Regeneration should heal hp every regen tick.";
}

// MM8 race innate starting resistances - Troll/Minotaur/Dark Elf each get a real bonus over
// their MM7-shaped base of 0 (see `mm8RaceStartingResistanceBonus` in CharacterMM8Abilities.h for the
// MM8-manual-sourced table, and `Character::GetBaseResistance` for the GameType/Race-gated hook).
GAME_TEST(MM8, RaceStartingResistance) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    Character &character = pParty->pCharacters[0];

    character.classType = CLASS_MM8_TROLL;
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_WATER), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_BODY), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_FIRE), 0);

    character.classType = CLASS_MM8_MINOTAUR;
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_SPIRIT), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_MIND), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_BODY), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_WATER), 0);

    character.classType = CLASS_MM8_DARK_ELF;
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_FIRE), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_AIR), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_WATER), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_EARTH), 5);
    EXPECT_EQ(character.GetBaseResistance(ATTRIBUTE_RESIST_MIND), 0);
}

// `Actor::AI_SpellAttack` used to warn-and-skip Poison Spray - MM8 assigns it to live monsters
// (Smuggler's Cove wererats among others), so they silently never cast it. Calls `AI_SpellAttack` directly
// with the same args the AI state machine passes from `AttackingRanged3`/`4` (Actor.cpp), matching this
// file's `DragonBreathAttack` pattern of exercising Actor-level combat mechanics without steering a live
// monster into the right AI state.
GAME_TEST(MM8, MonsterPoisonSpraySpellAttack) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    ASSERT_GT(pActors.size(), 0u);
    size_t actorId = pActors.size();
    for (size_t i = 0; i < pActors.size(); i++) {
        if (pActors[i].CanAct()) {
            actorId = i;
            break;
        }
    }
    ASSERT_LT(actorId, pActors.size()) << "Expected at least one live actor to cast.";

    AIDirection dir;
    dir.uDistance = 1000;
    dir.uYawAngle = 0;
    dir.uPitchAngle = 0;

    size_t spritesBefore = pSpriteObjects.size();
    Actor::AI_SpellAttack(static_cast<unsigned int>(actorId), &dir, SPELL_WATER_POISON_SPRAY, ABILITY_SPELL1,
                          CombinedSkillValue(5, MASTERY_MASTER));

    int sprayShots = 0;
    Pid casterPid = Pid(OBJECT_Actor, static_cast<unsigned int>(actorId));
    for (size_t i = spritesBefore; i < pSpriteObjects.size(); i++) {
        if (pSpriteObjects[i].uSpellID == SPELL_WATER_POISON_SPRAY && pSpriteObjects[i].spell_caster_pid == casterPid) {
            sprayShots++;
        }
    }
    EXPECT_EQ(sprayShots, 5) << "Master-mastery Poison Spray should fan out 5 projectiles, matching the party-side cast (CastSpellInfo.cpp).";
}

// Same stopgap as MonsterPoisonSpraySpellAttack above, for Spirit Lash - a melee-range-only direct
// hit (no travelling projectile) rather than a spray, so it's proven by damage dealt, not sprite count, and
// by confirming the melee-range gate (mirroring the party-side spell-fail-out-of-range check).
GAME_TEST(MM8, MonsterSpiritLashSpellAttack) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    ASSERT_GT(pActors.size(), 0u);
    size_t actorId = pActors.size();
    for (size_t i = 0; i < pActors.size(); i++) {
        if (pActors[i].CanAct()) {
            actorId = i;
            break;
        }
    }
    ASSERT_LT(actorId, pActors.size()) << "Expected at least one live actor to cast.";

    Actor &actor = pActors[actorId];
    actor.monsterInfo.level = 50;  // makes ActorHitOrMiss connect reliably so the test isn't RNG-flaky
    actor.monsterInfo.spell1Id = SPELL_SPIRIT_SPIRIT_LASH;
    actor.monsterInfo.spell1SkillMastery = CombinedSkillValue(10, MASTERY_MASTER);

    // In melee range: the cast must land and damage the party.
    actor.pos = pParty->pos + Vec3f(100, 0, 0);
    AIDirection nearDir;
    nearDir.uDistance = 100;
    nearDir.uYawAngle = 0;
    nearDir.uPitchAngle = 0;

    bool lashed = false;
    for (int attempt = 0; attempt < 50 && !lashed; attempt++) {
        for (Character &character : pParty->pCharacters) {
            character.health = character.GetMaxHealth();
        }
        int before = 0;
        for (Character &character : pParty->pCharacters) before += character.health;
        Actor::AI_SpellAttack(static_cast<unsigned int>(actorId), &nearDir, SPELL_SPIRIT_SPIRIT_LASH, ABILITY_SPELL1,
                              actor.monsterInfo.spell1SkillMastery);
        int after = 0;
        for (Character &character : pParty->pCharacters) after += character.health;
        if (after < before)
            lashed = true;
    }
    EXPECT_TRUE(lashed) << "Spirit Lash cast at melee range should damage a party member directly, mirroring the party-side cast (CastSpellInfo.cpp).";

    // Out of melee range: the party-side cast fails outright rather than damaging at range, and the monster
    // version must mirror that - no cast, no damage.
    actor.pos = pParty->pos + Vec3f(2000, 0, 0);
    AIDirection farDir;
    farDir.uDistance = 2000;
    farDir.uYawAngle = 0;
    farDir.uPitchAngle = 0;
    for (Character &character : pParty->pCharacters) {
        character.health = character.GetMaxHealth();
    }
    int healthBeforeFar = 0;
    for (Character &character : pParty->pCharacters) healthBeforeFar += character.health;
    for (int attempt = 0; attempt < 5; attempt++) {
        Actor::AI_SpellAttack(static_cast<unsigned int>(actorId), &farDir, SPELL_SPIRIT_SPIRIT_LASH, ABILITY_SPELL1,
                              actor.monsterInfo.spell1SkillMastery);
    }
    int healthAfterFar = 0;
    for (Character &character : pParty->pCharacters) healthAfterFar += character.health;
    EXPECT_EQ(healthAfterFar, healthBeforeFar) << "Spirit Lash beyond melee range must not damage the party.";
}

// MM8 Dragons wear no equipment at all - `CanEquip_RaceAndAlignmentCheck` (the single choke
// point every paperdoll equip attempt runs through) rejects every item for a live MM8 Dragon character.
GAME_TEST(MM8, DragonNoEquipment) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    Character &character = pParty->pCharacters[0];
    character.classType = CLASS_MM8_DRAGON;
    ASSERT_EQ(character.GetRace(), RACE_MM8_DRAGON);

    EXPECT_FALSE(character.CanEquip_RaceAndAlignmentCheck(ITEM_LEATHER_ARMOR));
    EXPECT_FALSE(character.CanEquip_RaceAndAlignmentCheck(ITEM_BRASS_RING));
    EXPECT_FALSE(character.CanEquip_RaceAndAlignmentCheck(ITEM_SPIKED_CLUB));

    // A non-Dragon MM8 character is unaffected - proves the gate is Dragon-specific, not a blanket MM8 change.
    Character &nonDragon = pParty->pCharacters[1];
    nonDragon.classType = CLASS_MM8_KNIGHT;
    ASSERT_NE(nonDragon.GetRace(), RACE_MM8_DRAGON);
    EXPECT_TRUE(nonDragon.CanEquip_RaceAndAlignmentCheck(ITEM_LEATHER_ARMOR));
}

// A Dragon party member was refused by the Island Training Grounds, so its level never went up.
// A Dragon trains like any other class: the hall takes the gold and raises the level.
GAME_TEST(MM8, DragonTrainsAtTrainingHall) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    Character &dragon = pParty->pCharacters[0];
    dragon.classType = CLASS_MM8_DRAGON;
    ASSERT_EQ(dragon.GetRace(), RACE_MM8_DRAGON);
    // The Island Training Grounds teach up to level 5, so level 4 trains to 5.
    dragon.uLevel = 4;
    dragon.experience = 1000000;
    pParty->SetGold(10000);
    int price = PriceCalculator::trainingCostForPlayer(&dragon, houseTable[HOUSE_TRAINING_HALL_EMERALD_ISLAND]);

    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1);
    game.tick(1);
    ASSERT_EQ(&pParty->activeCharacter(), &dragon);

    bool enteredHall = false;
    game.runGameRoutine([&] {
        enteredHall = enterHouse(HOUSE_TRAINING_HALL_EMERALD_ISLAND);
        if (enteredHall)
            createHouseUI(HOUSE_TRAINING_HALL_EMERALD_ISLAND);
    });
    ASSERT_TRUE(enteredHall) << "The Island Training Grounds should be open at new-game start time.";
    game.tick(5);
    ASSERT_TRUE(window_SpeakInHouse);
    selectProprietorDialogueOption(DIALOGUE_TRAINING_HALL_TRAIN);
    game.tick(1);

    EXPECT_EQ(dragon.uLevel, 5);
    EXPECT_EQ(pParty->GetGold(), 10000 - price);
}

// The MM8-aware `ResourceManager::eventsData()` path
// (added by the MM8 bootstrap work) resolves every relocated bootstrap source it added - `.bin` tables (originally
// `DataFiles/*.bin` in a vanilla MM8 install) and `.txt` tables (from `EnglishT.lod`) both come back through the
// same `eventsData()` call as MM7's `events.lod` entries (see ResourceManager.cpp), so no bootstrap table
// silently falls back to an empty blob under `GameType == MM8`.
//
// Deliberately excludes 3 known-missing legacy MM7 table names that MM8's `EnglishT.lod` doesn't ship at all
// (not a regression - see ResourceManager.cpp's comment on `npcdist.txt`, and for why
// `npcnames.txt` was replaced by `pcnames.txt`): `npcdist.txt`, `npcnames.txt`, `npcprof.txt`.
GAME_TEST(MM8, EventsDataBootstrapTablesResolve) {
    REQUIRE_MM8();

    static constexpr const char *kBinTables[] = {
        "ddeclist.bin", "dchest.bin", "dift.bin", "dmonlist.bin", "dobjlist.bin",
        "doverlay.bin", "dpft.bin", "dsft.bin", "dsounds.bin", "dtft.bin", "dtile.bin",
    };
    static constexpr const char *kTxtTables[] = {
        "2dEvents.txt", "MapStats.txt", "autonote.txt", "awards.txt", "class.txt", "credits.txt",
        "global.txt", "history.txt", "hostile.txt", "items.txt", "merchant.txt", "monsters.txt",
        "npcdata.txt", "npcgreet.txt", "npcgroup.txt", "npcnews.txt", "npctext.txt", "npctopic.txt",
        "pcnames.txt", "placemon.txt", "potion.txt", "potnotes.txt", "quests.txt", "rnditems.txt",
        "scroll.txt", "skilldes.txt", "spcitems.txt", "spells.txt", "stats.txt", "stditems.txt", "trans.txt",
    };

    std::vector<std::string> emptyTables;
    for (const char *name : kBinTables)
        if (engine->resources()->eventsData(name).empty())
            emptyTables.push_back(name);
    for (const char *name : kTxtTables)
        if (engine->resources()->eventsData(name).empty())
            emptyTables.push_back(name);

    EXPECT_TRUE(emptyTables.empty()) << "Bootstrap tables that resolved to an empty blob: " << join(emptyTables, ',');
}

// MM8's sound samples are plain .wav entries inside `data/EnglishD.lod` (loaded as
// `ResourceManager`, same LOD-compressed-entry format that images use there)
// instead of MM7's `sounds/audio.snd` container. Checks that real sample data decodes end-to-end
// (LOD entry -> zlib decompress -> ffmpeg WAV/IMA-ADPCM decode) for a few known sound ids, the
// same way `Issues.Issue1370` (GameTests_1000.cpp) already does for MM7's audio.snd path.
GAME_TEST(MM8, AudioSfx) {
    REQUIRE_MM8();

    EXPECT_GT(pAudioPlayer->getSoundLength(SOUND_ClickMinus), 0.0f); // UI click sound, short name.
    EXPECT_GT(pAudioPlayer->getSoundLength(SOUND_enter), 0.0f);
    EXPECT_GT(pAudioPlayer->getSoundLength(SOUND_fireBall), 0.0f);
}

// Sound names longer than 16 bytes failed to load because the lookup truncated them while the LOD reader keeps full names.
GAME_TEST(MM8, Audio_LongSoundNamesLoad) {
    REQUIRE_MM8();

    EXPECT_TRUE(pAudioPlayer->LoadSound("Fire_elemental attk"));
    EXPECT_TRUE(pAudioPlayer->LoadSound("dragon_hunter attk"));
    EXPECT_TRUE(pAudioPlayer->LoadSound("Fire_elemental aware"));
}

// Regression guard for this ticket's root-cause finding. Dagger Wound Island's own map
// data (`MapInfo::encounter2MonsterInternalName` = "Wimpy Pirate Warrior Male", chance=100) genuinely
// places a land-reachable pirate raid near the starting village via `SpawnPoint`/`SpawnEncounter` -
// the "hostiles are boat-only" conclusion was an artifact of a *separate* bug
// (`mm8MonsterTypeForMonsterId` collapsing every un-mapped MM8 species, including these pirates, onto
// the same `MONSTER_TYPE_UNUSED_RAT` placeholder, whose `hostile.txt` row is beyond the file's real
// 0-66 column range and silently defaults to friendly), not an absence of the mechanic. Fixed by
// giving the Pirate/Wimpy Pirate id ranges their real `hostile.txt` column. See
// for the full investigation.
GAME_TEST(MM8, DaggerWoundIslandHasLandReachablePirateRaid) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_GT(pParty->pCharacters.size(), 0);

    std::array<std::array<bool, 128>, 128> land{};
    for (int gy = 0; gy < 128; gy++)
        for (int gx = 0; gx < 128; gx++)
            land[gy][gx] = !pOutdoor->pTerrain.isWaterByGrid(Pointi(gx, gy));

    Pointi gSpawn = worldToGrid(pParty->pos);
    std::array<std::array<bool, 128>, 128> visited{};
    std::vector<Pointi> queue{gSpawn};
    visited[gSpawn.y][gSpawn.x] = true;
    for (size_t qi = 0; qi < queue.size(); qi++) {
        Pointi p = queue[qi];
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx == 0 && dy == 0)
                    continue;
                int nx = p.x + dx, ny = p.y + dy;
                if (nx >= 0 && nx < 128 && ny >= 0 && ny < 128 && !visited[ny][nx] && land[ny][nx]) {
                    visited[ny][nx] = true;
                    queue.push_back(Pointi(nx, ny));
                }
            }
        }
    }

    bool foundLandReachablePirate = false;
    for (Actor &actor : pActors) {
        if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
            continue;
        Pointi g = worldToGrid(actor.pos);
        bool reachable = g.x >= 0 && g.x < 128 && g.y >= 0 && g.y < 128 && visited[g.y][g.x];
        if (!reachable)
            continue;
        bool validMonsterId = actor.monsterId >= MONSTER_FIRST && actor.monsterId <= MONSTER_LAST;
        EXPECT_TRUE(validMonsterId) << "Land-reachable hostile actor has an invalid monsterId - "
            << "SpawnEncounter's real-monster-vs-desc-lookup mismatch (Actor.cpp:4325-4335) may need a look.";
        if (validMonsterId)
            EXPECT_TRUE(pMonsterStats->infos[actor.monsterId].internalName.contains("Pirate"))
                << "Unexpected land-reachable hostile: " << pMonsterStats->infos[actor.monsterId].internalName;
        foundLandReachablePirate = true;
    }
    EXPECT_TRUE(foundLandReachablePirate) << "Expected at least one land-reachable hostile pirate near "
        << "the Dagger Wound Island spawn - the recipe for the combat rung.";
}

// Whether `opcode`'s parsed `target_step` is a real branch target (vs. an unrelated union field
// that happens to alias `target_step`'s memory - only opcodes that assign `ir.target_step` during
// parse (EvtInstruction.cpp) count).
static bool evtOpcodeBranches(EvtOpcode opcode) {
    switch (opcode) {
        case EVENT_Compare:
        case EVENT_InputString:
        case EVENT_CheckSkill:
        case EVENT_OnCanShowDialogItemCmp:
        case EVENT_IsActorKilled:
        case EVENT_CanShowTopic_IsActorKilled:
        case EVENT_CheckSeason:
        case EVENT_CheckItemsCount:
        case EVENT_IsTotalBountyHuntingAwardInRange:
            return true;
        default:
            return false;
    }
}

// Static reachability walk over `program`'s `eventId` script, starting right after a
// timer trigger's own step. Mirrors `EvtInterpreter::executeOneEvent`'s control flow (sequential
// unless the opcode branches) but explores BOTH the fallthrough and the branch/jump target instead
// of picking one at runtime - a conservative over-approximation appropriate for an audit (may find
// a SummonMonsters gated behind a condition that isn't actually true today, but will never miss one
// that is reachable).
static std::vector<const EvtInstruction *> evtReachableSummons(const EvtProgram &program, int eventId, int startStep) {
    std::vector<const EvtInstruction *> hits;
    if (!program.hasEvent(eventId))
        return hits;

    const std::vector<EvtInstruction> &events = program.function(eventId);
    std::vector<int> visited;
    std::vector<int> stack{startStep};
    while (!stack.empty()) {
        int step = stack.back();
        stack.pop_back();
        if (step < 0 || std::ranges::contains(visited, step))
            continue;
        visited.push_back(step);

        auto it = std::ranges::find_if(events, [&](const EvtInstruction &e) { return e.step == step; });
        if (it == events.end())
            continue;

        if (it->opcode == EVENT_SummonMonsters)
            hits.push_back(&*it);

        if (it->opcode == EVENT_Exit || it->opcode == EVENT_OnTimer || it->opcode == EVENT_OnLongTimer || it->opcode == EVENT_OnMapReload || it->opcode == EVENT_OnMapLeave)
            continue; // Terminal/trigger opcodes - `executeOneEvent` returns -1 for these.

        if (it->opcode == EVENT_RandomGoTo) {
            for (int i = 0; i < it->data.random_goto_descr.random_goto_len; i++)
                stack.push_back(it->data.random_goto_descr.random_goto[i]);
            continue; // No fallthrough - always jumps to one of the random targets.
        }

        if (it->opcode == EVENT_Jmp) {
            stack.push_back(it->target_step);
            continue; // Unconditional jump - no fallthrough.
        }

        stack.push_back(step + 1);
        if (evtOpcodeBranches(it->opcode))
            stack.push_back(it->target_step);
    }
    return hits;
}

// Audit of every `EVENT_OnTimer`/`EVENT_OnLongTimer` trigger in `program`, and every
// `EVENT_SummonMonsters` reachable from each (see `evtReachableSummons`). Dumps one line per
// trigger and one per reachable summon to stdout - the raw material for
// project notes Not an assertion-bearing check by itself: `EventsData-
// BootstrapTablesResolve`/`DataValidator` already cover decode-correctness; this test's job is
// enumeration, and it only fails if a `.evt` file fails to parse at all.
static void auditTimerTriggers(std::string_view label, EvtProgram &program) {
    for (EvtOpcode opcode : {EVENT_OnTimer, EVENT_OnLongTimer}) {
        for (const EventTrigger &trigger : program.enumerateTriggers(opcode)) {
            const EvtInstruction &ir = program.instruction(trigger.eventId, trigger.eventStep);
            fmt::println("[TimerEventAudit] {} event {}:{} {}", label, trigger.eventId, trigger.eventStep, ir.toString(EVT_SOURCE_MAP));

            std::vector<const EvtInstruction *> hits = evtReachableSummons(program, trigger.eventId, trigger.eventStep + 1);
            if (hits.empty()) {
                fmt::println("[TimerEventAudit]     -> no SummonMonsters reachable in event {}", trigger.eventId);
            }
            for (const EvtInstruction *hit : hits) {
                fmt::println("[TimerEventAudit]     -> reaches {}", hit->toString(EVT_SOURCE_MAP));
            }
        }
    }
}

// Audit of event-timer spawns. No engine behavior
// change here - enumerates every `OnTimer`/`OnLongTimer` trigger and every `SummonMonsters` chain
// reachable from it, across `global.evt` and every per-map `.evt` file in the real MM8 install, and
// dumps them to stdout so they can be pasted into project notes See that doc
// for the suspect confirm/refute writeup and the precise fix ticket 2 should make.
GAME_TEST(MM8, TimerEventAudit) {
    REQUIRE_MM8();

    fmt::println("[TimerEventAudit] === global.evt ===");
    auditTimerTriggers("global.evt", engine->_globalEventMap);

    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const std::string &fileName = pMapTable->pInfos[map].fileName;
        std::string evtFileName = fmt::format("{}.evt", fileName.substr(0, fileName.size() - 4));
        EvtProgram localProgram = EvtProgram::load(engine->resources()->eventsData(evtFileName));
        fmt::println("[TimerEventAudit] === {} ({}) ===", evtFileName, pMapTable->pInfos[map].name);
        auditTimerTriggers(evtFileName, localProgram);
    }
}

// Advances game time in small steps, dismissing MM8's auto-triggered intro NPC dialogue (which
// otherwise pauses `gameTimer` and starves every `OnTimer` check,'s
// TimerEventRecurrenceProbe finding) whenever it pops up.
static void tickPastDialogue(EngineController &game, int iterations) {
    for (int i = 0; i < iterations; i++) {
        if (pDialogueWindow != nullptr) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        } else {
            game.tick(20);
        }
    }
}

// This supersedes the verdict below: `num` is `count u8` + `InvisibleAsDead u8`, so `00 01` is
// count 0 (all dead) + flag 1, NOT 256. The "unreachable" conclusion rested on the u16 misread; with the
// correct decode, wiping a raid group makes the gate true and the reinforcement wave fires (the test
// below now asserts that). Historical analysis follows.
//
// Out01 event 463's per-group `IsActorKilled(GROUPID, group, 256)` gate (steps 2-5,
// one per raid group 10-13) is real shipped data, not an engine mis-parse. Raw-byte evidence
// (dumped straight from a real GOG `out01.evt`, decompressed per `LodCompressionHeader_MM8`):
// step 2's payload is `01 0a 00 00 00 00 01 07` - policy=KILL_CHECK_GROUPID(1), param=0x0a(=10),
// then bytes 5-6 `00 01` LE = 0x0100 = 256 (the current `uint16 num` read), and byte 7 = 0x07 =
// `target_step`. That target_step (7) is exactly the first step of group 10's own
// `SummonMonsters` chain (steps 7-10); steps 3/4/5 decode identically for groups 11/12/13, with
// target_step 12/17/22 landing exactly on *their* own chains. Reinterpreting `num` as a uint8
// (byte 5 only, =0) would instead read `target_step` from byte 6 (=0x01), pointing every one of
// these checks at step 1 - breaking the alignment the current uint16 parse gets exactly right.
// The uint16-widened `num` field is therefore confirmed correct, not the suspected bug.
//
// `EvtInterpreter`'s `EVENT_IsActorKilled` case only takes `target_step` (jumps to the
// `SummonMonsters` chain) when the check is *true*; the real map never places anywhere near 256
// actors in any one group (out01's whole `pActors` roster tops out around 167), and a
// map reload resets `pActors` before `deadActors` could ever accumulate that high across visits -
// so this branch is permanently unreachable by design, not a missing-placeholder bug (b-secondary
// refuted too: there's no plausible "OE forgot to load 256 placeholders", the map data itself was
// never authored to hold that many). Verdict: (a) working-as-intended - out01's timer-gated
// `SummonMonsters` reinforcement wave is real but effectively vestigial/unreachable shipped
// content, and the epic's "the raid should recur regularly" premise doesn't hold for this data.
// See `project notes for the full byte grid.
//
// This replaces the `RecurringTimerSpawnFiresOnSchedule` out01 half, which manufactured
// 260 dead group-10 actors to force the (as now confirmed, unreachable-in-practice) 256 threshold
// and thus never actually observed real play - masking exactly this finding. This test instead
// kills only the raid group's own real, map-placed actors and confirms the threshold, and thus
// the reinforcement wave, is genuinely never reached.
GAME_TEST(MM8, DaggerWoundRaidReinforcementWaveFiresWhenGroupsCleared) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_DAGGER_WOUND_ISLAND);

    EXPECT_FALSE(pParty->_questBits[static_cast<QuestBit>(6)])
        << "QBits[6] should start clear on a new MM8 game - out01 event 463's QBits[6] gate would "
        << "otherwise short-circuit its entire recurring-spawn chain before it ever runs.";

    // Kill every real, map-placed actor in each of the four raid groups (10-13) - no manufactured
    // extra actors. If the 256-threshold were realistically reachable, wiping the entire shipped
    // roster of a group would be the closest any live playthrough could ever get to it.
    for (int group = 10; group <= 13; group++) {
        int totalBefore = 0;
        Actor::searchDeadActorsByGroup(&totalBefore, group);
        EXPECT_GT(totalBefore, 0) << "Expected out01 to place at least one real actor in group " << group << ".";
    }
    for (Actor &a : pActors) {
        if (a.group >= 10 && a.group <= 13 && !a.IsNotAlive())
            Actor::Die(a.id);
    }
    for (int group = 10; group <= 13; group++) {
        int total = 0;
        int dead = Actor::searchDeadActorsByGroup(&total, group);
        EXPECT_EQ(dead, total) << "Expected every real group-" << group << " actor to now be dead.";
        EXPECT_TRUE(Actor::isActorKilled(KILL_CHECK_GROUPID, group, 0)) << "count 0 = all dead.";
    }

    MapId daggerWoundMap = engine->_currentLoadedMapId;
    size_t baseline = pActors.size();
    tickPastDialogue(game, 60); // well over 2x event 463's ~600-game-second interval once unpaused.
    EXPECT_EQ(engine->_currentLoadedMapId, daggerWoundMap);
    EXPECT_GT(pActors.size(), baseline)
        << "With `num` decoded as count 0 + flag 1, event 463's gate is true once a raid group is "
        << "wiped, so its SummonMonsters reinforcement wave fires (it never could under the u16 misread).";
}

// Proves the recurring `OnTimer` -> `SummonMonsters` chain
// actually registers and fires on schedule, without a map reload, on a real per-map
// `.evt` file whose gate is genuinely reachable in normal play.
//
// out02 (Ravenshore) event 132 gates its `SummonMonsters` on `IsActorKilled(MONSTERID, 84/85/86,
// 0)` - the `count == 0` branch of `Actor::isActorKilled`, i.e. "every actor of that monster type
// on the map is dead", not an absolute threshold. That's satisfied by killing the actual matching
// actors already on the map (the same fork-only precondition-setup idiom `MM8.Combat` and
// the scenario corpus already use).
GAME_TEST(MM8, RecurringTimerSpawnFiresOnSchedule) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_DAGGER_WOUND_ISLAND);

    // --- out02: Ravenshore - an independently authored map, proving the subsystem is generic. ---
    game.teleportTo(MAP_MM8_RAVENSHORE, Vec3f(-18208, 16256, 200), 0);
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_RAVENSHORE);

    int killedGatingActors = 0;
    for (size_t i = 0; i < pActors.size(); i++) {
        MonsterId id = pActors[i].monsterId;
        if ((id == static_cast<MonsterId>(85) || id == static_cast<MonsterId>(86) || id == static_cast<MonsterId>(87)) &&
            pActors[i].aiState != Dead && pActors[i].aiState != Removed) {
            Actor::Die(i);
            killedGatingActors++;
        }
    }
    EXPECT_GT(killedGatingActors, 0) << "Expected Ravenshore to have live actors of monster id 85/86/87 to kill as the gating precondition.";
    ASSERT_TRUE(Actor::isActorKilled(KILL_CHECK_MONSTERID, 85, 0));
    ASSERT_TRUE(Actor::isActorKilled(KILL_CHECK_MONSTERID, 86, 0));
    ASSERT_TRUE(Actor::isActorKilled(KILL_CHECK_MONSTERID, 87, 0));

    MapId ravenshoreMap = engine->_currentLoadedMapId;
    size_t ravenshoreBaseline = pActors.size();
    // Killing the gating actors above leaves Ravenshore's OTHER ambient hostiles alive
    // and (since the `mm8HostilityMonsterTypeForMonsterId` fix) now correctly hostile
    // instead of silently misflagged friendly - over 20 ticks of real time they can now actually
    // close in and fight, and a party death mid-fight reloads to a temple map, tripping the "no
    // map reload" assertion below for a reason that has nothing to do with the timer this test
    // targets. Same real engine `debug.no_damage` isolation `MM8_SCENARIO_NO_DAMAGE`/`no_damage`
    // setup already use elsewhere in this file for exactly this kind of incidental-combat
    // isolation - restored after, since GAME_TEST runs many tests in one process.
    engine->config->debug.NoDamage.setValue(true);
    tickPastDialogue(game, 20);
    engine->config->debug.NoDamage.setValue(false);
    EXPECT_EQ(engine->_currentLoadedMapId, ravenshoreMap) << "Spawn wave must fire without a map reload.";
    EXPECT_GT(pActors.size(), ravenshoreBaseline) << "Expected out02's event 132 to fire its (one-shot) SummonMonsters on schedule.";
}

// MM8's IsActorKilled `num` is `count u8` + `InvisibleAsDead u8`, not a u16 (raw d06 ev6:
// `04 01000000 00 01 04`). Reading u16 made every flagged row demand >= 256 kills.
static MapId mm8MapByFileStem(const char *stem) {
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        const std::string &name = pMapTable->pInfos[map].fileName;
        if (!name.empty() && name.substr(0, name.rfind('.')) == stem)
            return map;
    }
    return MAP_INVALID;
}

GAME_TEST(MM8, EvtIsActorKilledCountFlagDecode) {
    REQUIRE_MM8();

    MapId d06 = mm8MapByFileStem("d06");
    ASSERT_NE(d06, MAP_INVALID);
    loadMapEventsAndStrings(d06);
    ASSERT_TRUE(engine->_localEventMap.hasEvent(6));
    const EvtInstruction *found = nullptr;
    for (const EvtInstruction &ir : engine->_localEventMap.function(6)) {
        if (ir.opcode == EVENT_IsActorKilled && ir.data.actor_descr.policy == KILL_CHECK_UNIQUENAME)
            found = &ir;
    }
    ASSERT_NE(found, nullptr) << "d06 ev6 should carry an IsActorKilled policy-4 row.";
    MM_INFO("[F15] d06 ev6 decoded: {}", found->toString(EVT_SOURCE_MAP));
    EXPECT_EQ(found->data.actor_descr.param, 1);
    EXPECT_EQ(found->data.actor_descr.num, 0) << "count byte (was 256 when read as u16)";
    EXPECT_TRUE(found->data.actor_descr.invisibleAsDead);
}

GAME_TEST(MM8, IsActorKilledPolicy4UniqueName) {
    REQUIRE_MM8();

    MapId d06 = mm8MapByFileStem("d06");
    ASSERT_NE(d06, MAP_INVALID);
    game.startNewGame();
    game.tick(5);
    game.teleportTo(d06, Vec3f(0, 0, 0), 0);
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, d06);

    Actor *cooper = nullptr;
    for (Actor &a : pActors) {
        if (a.uniqueNameIndex != 0)
            MM_INFO("[F15] d06 actor id={} uniqueNameIndex={} monsterId={} group={} aiState={}", a.id, a.uniqueNameIndex,
                         std::to_underlying(a.monsterInfo.id), a.group, std::to_underlying(a.aiState));
        if (a.uniqueNameIndex == 1)
            cooper = &a;
    }
    ASSERT_NE(cooper, nullptr) << "d06 should place Blackwell Cooper with uniqueNameIndex == 1.";

    EXPECT_FALSE(Actor::isActorKilled(KILL_CHECK_UNIQUENAME, 1, 0));
    Actor::Die(cooper->id);
    EXPECT_TRUE(Actor::isActorKilled(KILL_CHECK_UNIQUENAME, 1, 0));
}

// This ticket's own repro - Dagger Wound Island (`out01.odm`) event 503, step 0 is the
// real door trigger to Uplifted Library (`d40.blv`, `MAP_MM8_UPLIFTED_LIBRARY`). Checks the exact
// mechanism `Transition_StopSound_Autosave` (`Engine.cpp`) uses on a real, unmodified destination
// string: before the fix, `ir.str` carried an unparsed leading byte (`"\x01d40.blv"`), so
// `MapTable::GetMapInfo`'s exact (case-insensitive) match against `mapstats.txt`'s real fileName
// column could never succeed for ANY real door/decoration transition, not just this one.
//
// Doesn't drive this through the real `eventProcessor`/`Evt/Processor.cpp` production entry point
// end-to-end - doing so surfaces a separate, pre-existing "Leaking GUIWindows" assertion once the
// resulting map transition actually completes (`Engine::ResetCursor_Palettes_LODs_Level_Audio_SFT_Windows`),
// independent of this fix (confirmed: it still happens with the fix applied, i.e. on the now-successful
// resolution path) - a GAME_TEST-harness/engine-state gap in driving a synthetic mid-air door
// trigger to full completion, not a leading-byte symptom. Root-caused, not fixed here; filed as a
// separate follow-up.
GAME_TEST(MM8, JAJ1235MoveToMapResolvesRealDestination) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    const EvtInstruction &ir = engine->_localEventMap.instruction(503, 0);
    ASSERT_EQ(ir.opcode, EvtOpcode::EVENT_MoveToMap);
    ASSERT_EQ(std::to_underlying(ir.data.move_map_descr.house_id), 0); // A plain door, not a house-entry popup.

    EXPECT_EQ(ir.str, "d40.blv");
    EXPECT_EQ(pMapTable->GetMapInfo(ir.str), MAP_MM8_UPLIFTED_LIBRARY);
}

// `buildPaperdollIndexByType` replaced 5 hardcoded `ItemId` tables (`paperdoll_helm_indexByType`
// et al, UICharacter.cpp) that assumed MM7's `items.txt` row order - under real MM8 data (the MM8
// block shift) none of their keys matched a real equipped item's id, so the doll-draw code's
// `index = valueOr(table, itemId, -1)` always fell back to -1 and silently skipped the whole slot.
// Checks the fix two ways: (1) every slot's table is non-empty, contiguous from 0, and within the fixed
// C array capacity each slot's coordinate/texture tables were declared with (a regression net against
// the OOB-index crash this fix's dynamic-sized load loops would hit otherwise); (2) end-to-end, a real
// cheapest-common helm equipped on the active character now resolves to a valid (non -1) tier index -
// the exact symptom the ticket reports, reproduced and fixed.
GAME_TEST(MM8, PaperdollEquipmentIndexByType) {
    REQUIRE_MM8();

    static const std::vector<std::pair<ItemType, size_t>> kSlots = {
        {ITEM_TYPE_HELMET, 16},
        {ITEM_TYPE_BOOTS, 6},  // paperdoll_boots_texture is [4][6], not 7 (paperdoll_Boot's own coord array is oversized)
        {ITEM_TYPE_CLOAK, 10},
        {ITEM_TYPE_BELT, 7},
        {ITEM_TYPE_ARMOUR, 17},
    };

    for (auto [type, capacity] : kSlots) {
        std::unordered_map<ItemId, int> table = buildPaperdollIndexByType(type);
        ASSERT_FALSE(table.empty()) << "No RARITY_COMMON items of type " << std::to_underlying(type)
                                     << " found - real MM8 item data changed?";
        ASSERT_LE(table.size(), capacity) << "Type " << std::to_underlying(type) << " has more common items ("
                                           << table.size() << ") than its paperdoll coordinate/texture arrays "
                                              "have slots (" << capacity << ") - would index out of bounds.";

        std::vector<bool> seenIndex(table.size(), false);
        for (const auto &[itemId, index] : table) {
            ASSERT_GE(index, 0);
            ASSERT_LT(static_cast<size_t>(index), table.size()) << "Index isn't a contiguous 0.." << table.size() - 1 << " range.";
            ASSERT_FALSE(seenIndex[index]) << "Duplicate index " << index;
            seenIndex[index] = true;
            EXPECT_EQ(pItemTable->items[itemId].type, type);
            EXPECT_EQ(pItemTable->items[itemId].rarity, RARITY_COMMON);
        }
    }

    game.startNewGame();
    game.tick(5);

    Character &character = pParty->pCharacters[0];
    ItemId cheapestHelmId = ITEM_NULL;
    for (const auto &[itemId, index] : buildPaperdollIndexByType(ITEM_TYPE_HELMET))
        if (index == 0)
            cheapestHelmId = itemId;
    ASSERT_NE(cheapestHelmId, ITEM_NULL);

    Item helm;
    helm.Reset();
    helm.itemId = cheapestHelmId;
    character.inventory.equip(ITEM_SLOT_HELMET, helm);

    InventoryEntry equippedHelm = character.inventory.entry(ITEM_SLOT_HELMET);
    ASSERT_TRUE(equippedHelm);
    std::unordered_map<ItemId, int> helmTable = buildPaperdollIndexByType(ITEM_TYPE_HELMET);
    EXPECT_TRUE(helmTable.contains(equippedHelm->itemId))
        << "Real equipped helm " << pItemTable->items[cheapestHelmId].name << " (id "
        << std::to_underlying(cheapestHelmId) << ") still resolves to no tier index - paperdoll slot would be skipped.";
}

// `DrawMm8Doll` (UIPartyCreation.cpp) drew the character-record doll purely from
// `character.uCurrentFace` and never read `character.inventory` at all - the live-GL
// before/after-equip capture pair (this exact method: `EngineController::goToInventory`,
// `MakeFullScreenshot()` inside `runGameRoutine`) was byte-identical on pre-fix master. RED,
// re-confirmed fresh on this run before landing the fix (see the ticket's Linear comment for the
// logged hashes/pixel counts): `changedInsideBox == 0`. GREEN asserts the fix: equipping a real
// common armour item changes pixels strictly inside `kMm8CharacterRecordDollBox`
// (`{467, 22, 173, 345}`, UICharacter.cpp) and changes NOTHING outside it - the ticket's own
// acceptance criteria calls a diff bleeding outside the box a defect, not a pass.
GAME_TEST(MM8, DrawMm8DollRendersEquippedArmor) {
    REQUIRE_MM8();

    // Same reasoning as GameTests_ScenarioReplay.cpp's `writeFailTraceScreenshot`: under `--headless`
    // `render` is a `NullRenderer` returning a blank placeholder image for every capture, so a diff
    // between "before" and "after" would always read zero regardless of the fix - a false negative,
    // not a real check. Skip honestly instead of asserting against a fake pass/fail. This is the ONLY
    // condition that skips - a real GL renderer was measured to a real GL renderer (headless or not, offscreen or
    // not) always produces a real frame on this project's runner, so a blank capture on any non-
    // NullRenderer path below is a genuine FAIL via `assertFrameNotBlank`, never a silent skip.
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer to capture - run non-headless (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2); // `goToInventory`'s own last tick updates state one frame before the render catches up.

    RgbaImage before;
    game.runGameRoutine([&] { before = render->MakeFullScreenshot(); });
    ASSERT_EQ(before.width(), 640);
    ASSERT_EQ(before.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(before));

    // Cheapest real common armour item - same "don't guess an id, derive it from real data" idiom
    // `PaperdollEquipmentIndexByType` above already uses for a helm.
    ItemId cheapestArmorId = ITEM_NULL;
    for (const auto &[itemId, index] : buildPaperdollIndexByType(ITEM_TYPE_ARMOUR))
        if (index == 0)
            cheapestArmorId = itemId;
    ASSERT_NE(cheapestArmorId, ITEM_NULL);

    Character &character = pParty->pCharacters[0];
    Item armor;
    armor.Reset();
    armor.itemId = cheapestArmorId;
    character.inventory.equip(ITEM_SLOT_ARMOUR, armor);

    game.tick(2); // Let the inventory screen redraw with the new equipment.

    RgbaImage after;
    game.runGameRoutine([&] { after = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(after));

    DollBoxChanges changed = countDollBoxChanges(before, after, kDollBox);

    MM_INFO("[DollArmour] armour id {} ('{}'): changedInsideBox={} changedOutsideBox={}",
                 std::to_underlying(cheapestArmorId), pItemTable->items[cheapestArmorId].name,
                 changed.inside, changed.outside);

    // Evidence for the Linear comment - both frames + a crop of just the doll box, so the ticket's
    // required RED->GREEN hashes/screenshots don't depend on re-running this test to reproduce.
    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj1361", ec);
    dumpPng("test/output/jaj1361/before-equip.png", before);
    dumpPng("test/output/jaj1361/after-equip-armor.png", after);

    EXPECT_GT(changed.inside, 0) << "Equipping a real common armour item changed no pixels inside "
                                       "the doll box - DrawMm8Doll still isn't compositing equipment.";
    EXPECT_EQ(changed.outside, 0) << "Equipping armour changed pixels OUTSIDE the doll box - "
                                        "a regression, not a rendering fix.";
}

// `DrawMm8Doll` composited equipped body armour but not the main-hand weapon -
// this test proves the fix the same way the `DrawMm8DollRendersEquippedArmor` did:
// equipping a real weapon changes pixels strictly inside the doll box and nothing outside it.
GAME_TEST(MM8, DrawMm8DollRendersEquippedWeapon) {
    REQUIRE_MM8();

    // See DrawMm8DollRendersEquippedArmor above: this is the only skip condition - a blank capture
    // on any non-NullRenderer path is a genuine FAIL via `assertFrameNotBlank`, never a silent skip.
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer to capture - run non-headless (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2); // `goToInventory`'s own last tick updates state one frame before the render catches up.

    RgbaImage before;
    game.runGameRoutine([&] { before = render->MakeFullScreenshot(); });
    ASSERT_EQ(before.width(), 640);
    ASSERT_EQ(before.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(before));

    // Cheapest real common sword - same "derive it from real data, don't hardcode an id" idiom
    // the armour test uses for its cheapest armour item.
    ItemId swordId = pItemTable->startingItemForSkill(SKILL_SWORD);
    ASSERT_NE(swordId, ITEM_NULL);

    Character &character = pParty->pCharacters[0];
    Item weapon;
    weapon.Reset();
    weapon.itemId = swordId;
    character.inventory.equip(ITEM_SLOT_MAIN_HAND, weapon);

    game.tick(2); // Let the inventory screen redraw with the new equipment.

    RgbaImage after;
    game.runGameRoutine([&] { after = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(after));

    DollBoxChanges changed = countDollBoxChanges(before, after, kDollBox);

    MM_INFO("[DollWeapon] weapon id {} ('{}'): changedInsideBox={} changedOutsideBox={}",
                 std::to_underlying(swordId), pItemTable->items[swordId].name,
                 changed.inside, changed.outside);

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2050", ec);
    dumpPng("test/output/jaj2050/before-equip.png", before);
    dumpPng("test/output/jaj2050/after-equip-weapon.png", after);

    EXPECT_GT(changed.inside, 0) << "Equipping a real weapon changed no pixels inside the doll "
                                       "box - DrawMm8Doll still isn't compositing the weapon.";
    EXPECT_EQ(changed.outside, 0) << "Equipping a weapon changed pixels OUTSIDE the doll box - "
                                        "a regression, not a rendering fix.";
}

// Same as above, but with BOTH armour and weapon equipped in one continuous run - proves
// the armour compositing isn't regressed by this ticket's weapon change (both layers coexist,
// matching the live-original capture which shows the two composited simultaneously).
GAME_TEST(MM8, DrawMm8DollRendersEquippedArmorAndWeaponTogether) {
    REQUIRE_MM8();

    // See DrawMm8DollRendersEquippedArmor above: this is the only skip condition - a blank capture
    // on any non-NullRenderer path is a genuine FAIL via `assertFrameNotBlank`, never a silent skip.
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer to capture - run non-headless (see project notes).";

    game.startNewGame();
    // A status-bar message left by an earlier test in the same process expires between the two captures and shows up
    // as changed pixels outside the doll box. Start from a clean bar.
    game.runGameRoutine([&] { engine->_statusBar->clearAll(); });
    game.goToInventory(0);
    game.tick(2);

    RgbaImage before;
    game.runGameRoutine([&] { before = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(before));

    // A second no-op frame: pixels that differ between the two are animation/timing noise (CI flaked at
    // changedOutsideBox=398 under shard load), not the equip, so they are excluded from the outside-box count.
    game.tick(2);
    RgbaImage before2;
    game.runGameRoutine([&] { before2 = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(before2));

    ItemId cheapestArmorId = ITEM_NULL;
    for (const auto &[itemId, index] : buildPaperdollIndexByType(ITEM_TYPE_ARMOUR))
        if (index == 0)
            cheapestArmorId = itemId;
    ASSERT_NE(cheapestArmorId, ITEM_NULL);
    ItemId swordId = pItemTable->startingItemForSkill(SKILL_SWORD);
    ASSERT_NE(swordId, ITEM_NULL);

    Character &character = pParty->pCharacters[0];
    Item armor;
    armor.Reset();
    armor.itemId = cheapestArmorId;
    character.inventory.equip(ITEM_SLOT_ARMOUR, armor);
    Item weapon;
    weapon.Reset();
    weapon.itemId = swordId;
    character.inventory.equip(ITEM_SLOT_MAIN_HAND, weapon);

    game.tick(2);

    RgbaImage after;
    game.runGameRoutine([&] { after = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(after));

    DollBoxChanges changed = countDollBoxChanges(before, after, kDollBox, &before2);

    MM_INFO("[DollWeapon] armour+weapon together: changedInsideBox={} changedOutsideBox={}",
                 changed.inside, changed.outside);

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2050", ec);
    dumpPng("test/output/jaj2050/after-equip-armor-and-weapon.png", after);

    EXPECT_GT(changed.inside, 0);
    EXPECT_EQ(changed.outside, 0);
}

// The epic's "cheap structural layer" - the three pixel tests above all
// `GTEST_SKIP` under `--headless` (no GL framebuffer to capture), and CI's `MM8 GAME_TEST suite`
// step runs `--headless`, so nothing at all guards `DrawMm8Doll`'s composition on that path today.
// This test calls `ComputeMm8DollBodyLayout`/`ComputeMm8DollEquipmentLayers` directly - the SAME
// pure functions `DrawMm8Doll` itself draws from (extracted by this ticket for exactly this reason,
// see UIPartyCreation.h) - and asserts the COMPOSITION (which asset, at what rect), not pixels, so
// it runs to completion under `--headless` and needs no GL at all.
GAME_TEST(MM8, DrawMm8DollEquipmentLayersComposition) {
    REQUIRE_MM8();

    game.startNewGame();

    // Cheapest real common armour item + a real starting sword - same "derive from real data, don't
    // hardcode an id" idiom the pixel tests above use.
    ItemId cheapestArmorId = ITEM_NULL;
    for (const auto &[itemId, index] : buildPaperdollIndexByType(ITEM_TYPE_ARMOUR))
        if (index == 0)
            cheapestArmorId = itemId;
    ASSERT_NE(cheapestArmorId, ITEM_NULL);
    ItemId swordId = pItemTable->startingItemForSkill(SKILL_SWORD);
    ASSERT_NE(swordId, ITEM_NULL);

    Character &character = pParty->pCharacters[0];
    Item armor;
    armor.Reset();
    armor.itemId = cheapestArmorId;
    character.inventory.equip(ITEM_SLOT_ARMOUR, armor);
    Item weapon;
    weapon.Reset();
    weapon.itemId = swordId;
    character.inventory.equip(ITEM_SLOT_MAIN_HAND, weapon);

    // Real body/rhand positions for this portrait + the character-record doll box - built directly,
    // not navigated to, and NOT re-derived here: a second copy of this positioning arithmetic could
    // silently drift from what `DrawMm8Doll` actually uses (see `ComputeMm8DollBodyLayout`'s own
    // comment in UIPartyCreation.h).
    Mm8DollBodyLayout layout = ComputeMm8DollBodyLayout(character, kDollBox);
    ASSERT_NE(layout.body, nullptr) << "No doll body art for this portrait - can't check composition without it.";
    ASSERT_NE(layout.rhand, nullptr) << "No rhand doll art for this portrait - the weapon layer anchors to it.";

    std::vector<Mm8DollEquipmentLayer> layers =
        ComputeMm8DollEquipmentLayers(character, layout.body, layout.bodyPos, layout.rhand, layout.rhandPos);

    const Mm8DollEquipmentLayer *armorLayer = nullptr;
    const Mm8DollEquipmentLayer *weaponLayer = nullptr;
    for (const Mm8DollEquipmentLayer &layer : layers) {
        if (layer.kind == Mm8DollLayerKind::Armor)
            armorLayer = &layer;
        else if (layer.kind == Mm8DollLayerKind::Weapon)
            weaponLayer = &layer;
    }

    // (a) the armour doll sprite DrawMm8Doll resolves for the equipped armour is a non-empty,
    // actually-resolving asset name.
    ASSERT_NE(armorLayer, nullptr) << "Equipping a real common armour item produced no armor layer - "
                                       "DrawMm8Doll isn't compositing armor.";
    EXPECT_FALSE(armorLayer->assetName.empty());
    EXPECT_TRUE(assets->hasIconsLodEntry(armorLayer->assetName))
        << "Armor layer asset '" << armorLayer->assetName << "' doesn't resolve to a real icons.lod entry.";

    // (b) the weapon layer resolves to the equipped item's own GetIconName() - not the item{:03}vN
    // doll-scale convention armour uses.
    ASSERT_NE(weaponLayer, nullptr) << "Equipping a real weapon produced no weapon layer - "
                                        "DrawMm8Doll isn't compositing the weapon.";
    InventoryEntry equippedWeapon = character.inventory.entry(ITEM_SLOT_MAIN_HAND);
    ASSERT_TRUE(equippedWeapon);
    EXPECT_FALSE(weaponLayer->assetName.empty());
    EXPECT_EQ(weaponLayer->assetName, equippedWeapon->GetIconName());
    EXPECT_TRUE(assets->hasIconsLodEntry(weaponLayer->assetName))
        << "Weapon layer asset '" << weaponLayer->assetName << "' doesn't resolve to a real icons.lod entry.";

    // (c) both layers' destination rects fall inside the doll box, with the weapon anchored at the
    // rhand grip landmark.
    //
    // A strict full-Recti
    // `kDollBox.contains(dstRect)` check fails on a clean tree for the ARMOUR layer specifically -
    // this run's cheapest common armour (item 84 "Leather Jerkin", real complection-1 texture
    // `item084v1`, 119x144) overflows the box's right edge by 7px / 93 fully-opaque pixels
    // (alpha==255, not transparent padding - confirmed by decoding the real texture and scanning
    // its alpha channel). This is a pre-existing DrawMm8Doll characteristic, not something this
    // ticket's extraction changed (the extracted function reproduces the exact same texture/bodyPos
    // DrawMm8Doll always drew - see ComputeMm8DollEquipmentLayers) and not a case the
    // pixel tests above ever actually caught (they only run non-headless, which nothing in
    // CI does today). Filed as a follow-up (see the Linear ticket) rather than fixed here - out of
    // scope per this ticket's own "Fixing any doll rendering defect this check happens to expose"
    // exclusion. A literal full-containment assertion would make this check permanently red for a
    // reason unrelated to composition LOGIC (right asset, right anchor - both hold), so instead it
    // asserts the layer is anchored inside the box and *mostly* contained by it (>50% of its own
    // area overlaps the box - a wide margin above the ~94% this known case measures, but tight
    // enough to fail hard on an actual logic break, e.g. a layer positioned in the wrong quadrant of
    // the screen entirely, which would overlap ~0%).
    auto overlapFraction = [&](const Recti &dst) {
        Recti overlap = kDollBox & dst;
        if (overlap.isEmpty())
            return 0.0;
        return static_cast<double>(overlap.w) * overlap.h / (static_cast<double>(dst.w) * dst.h);
    };
    EXPECT_TRUE(kDollBox.contains(armorLayer->dstRect.topLeft()))
        << "Armor layer's top-left " << armorLayer->dstRect.x << "," << armorLayer->dstRect.y << " isn't inside the doll box.";
    EXPECT_GT(overlapFraction(armorLayer->dstRect), 0.5)
        << "Armor layer rect {" << armorLayer->dstRect.x << "," << armorLayer->dstRect.y << ","
        << armorLayer->dstRect.w << "," << armorLayer->dstRect.h << "} isn't mostly inside the doll box.";
    EXPECT_TRUE(kDollBox.contains(weaponLayer->dstRect.topLeft()))
        << "Weapon layer's top-left " << weaponLayer->dstRect.x << "," << weaponLayer->dstRect.y << " isn't inside the doll box.";
    EXPECT_GT(overlapFraction(weaponLayer->dstRect), 0.5)
        << "Weapon layer rect {" << weaponLayer->dstRect.x << "," << weaponLayer->dstRect.y << ","
        << weaponLayer->dstRect.w << "," << weaponLayer->dstRect.h << "} isn't mostly inside the doll box.";

    Pointi grip = layout.rhandPos + FindHandGripPoint(layout.rhand);
    const Pointi &anchor = pItemTable->items[swordId].paperdollAnchorOffset;
    Pointi expectedWeaponPos(grip.x - anchor.x, grip.y - anchor.y);
    EXPECT_EQ(weaponLayer->dstRect.topLeft(), expectedWeaponPos)
        << "Weapon layer isn't anchored at rhand's own grip landmark (FindHandGripPoint).";
}

// `equipmentHitMap` (`UICharacter.h`) drives `OnPaperdollLeftClick`'s un-equip z-pick and
// `UIPopup.cpp`'s doll tooltip, but was only ever filled by MM7's `CharacterUI_DrawPaperdoll` -
// `DrawMm8Doll` never touched it, so a real click on the MM8 doll always missed (armour "doesn't come
// off", the founder's own report). Headless-safe (no pixel capture needed - a real simulated mouse
// click through the normal event queue, same as `click-ui`'s `pBtn_ExitCancel` case) unlike the pixel
// tests above.
GAME_TEST(MM8, DollClickUnequipsArmourOnOpaqueHitAndMissesElsewhere) {
    REQUIRE_MM8();

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);

    ItemId cheapestArmorId = ITEM_NULL;
    for (const auto &[itemId, index] : buildPaperdollIndexByType(ITEM_TYPE_ARMOUR))
        if (index == 0)
            cheapestArmorId = itemId;
    ASSERT_NE(cheapestArmorId, ITEM_NULL);

    Character &character = pParty->pCharacters[0];
    Item armor;
    armor.Reset();
    armor.itemId = cheapestArmorId;
    character.inventory.equip(ITEM_SLOT_ARMOUR, armor);

    game.tick(2); // Let the doll redraw and equipmentHitMap refill for the new equip.

    // The SAME layer DrawMm8Doll itself just composited and equipmentHitMap was just filled from -
    // ComputeMm8DollBodyLayout/ComputeMm8DollEquipmentLayers, not a second copy of the anchor math.
    Mm8DollBodyLayout layout = ComputeMm8DollBodyLayout(character, kDollBox);
    ASSERT_NE(layout.body, nullptr) << "No doll body art for this portrait.";
    std::vector<Mm8DollEquipmentLayer> layers = ComputeMm8DollEquipmentLayers(character, layout.body, layout.bodyPos, layout.rhand, layout.rhandPos);
    const Mm8DollEquipmentLayer *armorLayer = nullptr;
    for (const Mm8DollEquipmentLayer &layer : layers)
        if (layer.kind == Mm8DollLayerKind::Armor)
            armorLayer = &layer;
    ASSERT_NE(armorLayer, nullptr) << "Equipping armour produced no armor layer.";

    // A real click only ever lands inside pCharacterScreen_DollBtn's own hitbox - clamp the search
    // to that (intersected with the doll box) so this test can't pick an opaque pixel that a real
    // player could never actually click (the armour layer can overflow the
    // doll box/screen edge).
    ASSERT_NE(pCharacterScreen_DollBtn, nullptr);
    Recti clickableRegion = kDollBox & pCharacterScreen_DollBtn->rect;
    std::shared_ptr<GraphicsImage> armorTexture = assets->getImage_Alpha(armorLayer->assetName);
    Pointi hitPoint = findClickableOpaquePixel(armorTexture, armorLayer->dstRect.topLeft(), clickableRegion);
    ASSERT_NE(hitPoint.x, -1) << "Armor layer asset '" << armorLayer->assetName << "' has no opaque pixel reachable by a real click.";

    // Sanity: equipmentHitMap itself already agrees with the pixel we're about to click, and reading
    // it back through the SAME point UIPopup.cpp:2004's doll-tooltip code reads resolves a real,
    // non-empty entry for the equipped armour - proves the tooltip read path works too, not just the
    // click path.
    int queriedItemIndex = equipmentHitMap.query(hitPoint, -1);
    ASSERT_NE(queriedItemIndex, -1) << "equipmentHitMap doesn't cover the armor layer's own opaque, clickable pixel - the fix isn't wired.";
    InventoryEntry tooltipEntry = character.inventory.entry(queriedItemIndex);
    ASSERT_TRUE(static_cast<bool>(tooltipEntry)) << "equipmentHitMap's stored index doesn't resolve to a real inventory entry.";
    EXPECT_EQ(tooltipEntry->itemId, cheapestArmorId);

    // Miss point: the doll box's own top-left corner, deliberately outside the armour layer's rect -
    // must NOT unequip anything (a hitmap that covers the whole box/button regardless of pixel
    // transparency would wrongly pass the hit-click assertion below too, so this half is required).
    Pointi missPoint = kDollBox.topLeft() + Pointi(2, 2);
    ASSERT_FALSE(armorLayer->dstRect.contains(missPoint)) << "Test's own miss point accidentally lands inside the armor layer's rect - pick another corner.";
    ASSERT_EQ(equipmentHitMap.query(missPoint, -1), -1) << "Test's own miss point unexpectedly hits something in the hitmap.";

    game.pressAndReleaseButton(BUTTON_LEFT, missPoint.x, missPoint.y);
    game.tick(3);
    EXPECT_TRUE(static_cast<bool>(character.inventory.entry(ITEM_SLOT_ARMOUR)))
        << "A click that misses the armor sprite unequipped it anyway.";
    EXPECT_EQ(pParty->pPickedItem.itemId, ITEM_NULL) << "A miss click shouldn't pick anything up.";

    // Real click on an opaque, clickable armour pixel - must unequip and pick the item up (the same
    // `pParty->setHoldingItem(inventory.take(entry))` OnPaperdollLeftClick's own z-pick branch does).
    game.pressAndReleaseButton(BUTTON_LEFT, hitPoint.x, hitPoint.y);
    game.tick(3);
    EXPECT_FALSE(static_cast<bool>(character.inventory.entry(ITEM_SLOT_ARMOUR)))
        << "Clicking an opaque armor pixel didn't unequip it - equipmentHitMap still isn't filled from DrawMm8Doll's own layers.";
    EXPECT_EQ(pParty->pPickedItem.itemId, cheapestArmorId)
        << "Unequipped armour should be picked up into the cursor's held item.";
}

// The fix reads generically off `ComputeMm8DollEquipmentLayers`' own `kind`, not an
// armour-specific code path - proves that by equipping ONLY a weapon (no armour at all) and
// clicking its own opaque pixel the same way.
GAME_TEST(MM8, DollClickUnequipsWeaponOnOpaqueHit) {
    REQUIRE_MM8();

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);

    ItemId swordId = pItemTable->startingItemForSkill(SKILL_SWORD);
    ASSERT_NE(swordId, ITEM_NULL);

    Character &character = pParty->pCharacters[0];
    Item weapon;
    weapon.Reset();
    weapon.itemId = swordId;
    character.inventory.equip(ITEM_SLOT_MAIN_HAND, weapon);

    game.tick(2);

    Mm8DollBodyLayout layout = ComputeMm8DollBodyLayout(character, kDollBox);
    ASSERT_NE(layout.body, nullptr);
    ASSERT_NE(layout.rhand, nullptr) << "No rhand doll art for this portrait - the weapon layer anchors to it.";
    std::vector<Mm8DollEquipmentLayer> layers = ComputeMm8DollEquipmentLayers(character, layout.body, layout.bodyPos, layout.rhand, layout.rhandPos);
    const Mm8DollEquipmentLayer *weaponLayer = nullptr;
    for (const Mm8DollEquipmentLayer &layer : layers)
        if (layer.kind == Mm8DollLayerKind::Weapon)
            weaponLayer = &layer;
    ASSERT_NE(weaponLayer, nullptr) << "Equipping a weapon produced no weapon layer.";

    ASSERT_NE(pCharacterScreen_DollBtn, nullptr);
    Recti clickableRegion = kDollBox & pCharacterScreen_DollBtn->rect;
    std::shared_ptr<GraphicsImage> weaponTexture = assets->getImage_Alpha(weaponLayer->assetName);
    Pointi hitPoint = findClickableOpaquePixel(weaponTexture, weaponLayer->dstRect.topLeft(), clickableRegion);
    ASSERT_NE(hitPoint.x, -1) << "Weapon layer asset '" << weaponLayer->assetName << "' has no opaque pixel reachable by a real click.";

    game.pressAndReleaseButton(BUTTON_LEFT, hitPoint.x, hitPoint.y);
    game.tick(3);
    EXPECT_FALSE(static_cast<bool>(character.inventory.entry(ITEM_SLOT_MAIN_HAND)))
        << "Clicking an opaque weapon pixel didn't unequip it - the fix isn't kind-generic.";
    EXPECT_EQ(pParty->pPickedItem.itemId, swordId);
}

// `DrawMm8Doll`'s composite (body/hands/armour/weapon) is now clipped to its own `box`
// (`render->SetUIClipRect(box)`/`ResetUIClipRect()`) instead of drawing each layer at its native
// sprite size with no containment. Proves the clip with real pixels, not just the structural
// "layer mostly overlaps the box" check `DrawMm8DollEquipmentLayersComposition` above does (that
// test explicitly accepts the pre-fix ~94% overlap as a pass - see its own comment - so it can't
// tell clipped from unclipped either).
//
// Targets `kMm8DollPreviewBox` (the create-character screen's doll panel), NOT
// `kMm8CharacterRecordDollBox` the pixel tests above use: the character-record box's right edge
// is exactly the screen's own 640px render width, so this ticket's own measured ~7px armour
// overflow was already off-framebuffer there regardless of clipping (see the golden-frame test's
// own "why the diff is 0%" finding in its closing comment/Linear history) - that box structurally
// cannot distinguish clipped from unclipped. `kMm8DollPreviewBox`'s right edge has real
// on-screen slack before the screen edge, so an unclipped overflow of this size lands on
// visible framebuffer pixels there - this box can actually tell the two apart.
GAME_TEST(MM8, DrawMm8DollPreviewClipsOverflowingArmor) {
    REQUIRE_MM8();

    // See DrawMm8DollRendersEquippedArmor above: this is the only skip condition - a blank capture
    // on any non-NullRenderer path is a genuine FAIL via assertFrameNotBlank, never a silent skip.
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer to capture - run non-headless/--offscreen (see project notes).";

    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_PARTY_CREATION);

    Character &character = pParty->pCharacters[0];

    // Deliberately NOT pinning classType/uCurrentFace/uVoiceID here, unlike DrawMm8DollGoldenFrame
    // above: this test needs the specific (bodyPos, armour texture) COMBINATION that actually
    // overflows kMm8DollPreviewBox, not just a deterministic texture name. A debug sweep
    // over all 20 portraits x both sexes (see the ticket's Linear comment for the full table) found
    // the overflow is portrait-dependent - e.g. `uCurrentFace=0` resolves to a
    // DIFFERENT, narrower body position that does NOT overflow either doll box at all (bodyPos
    // shifts with body-sprite width per portrait, armour texture size does not). The screen's own
    // freshly-opened DEFAULT character (`uCurrentFace=1`, Female Knight - pinned as a regression
    // baseline, asserted by `CharCreateControls` above) is exactly the case the sweep
    // confirms DOES overflow, and matches this ticket's own original bug report byte-for-byte
    // (armour dstRect {528,50,119,144} against `kMm8CharacterRecordDollBox`) - so no manual pin is
    // needed at all, just assert the default landed where expected before relying on it.
    ASSERT_EQ(character.classType, mm8BaseClassForRace(RACE_MM8_KNIGHT)) << "Default character drifted.";
    ASSERT_EQ(character.uCurrentFace, 1) << "Default character drifted.";

    game.tick(2); // Let the screen redraw before capturing "before".

    RgbaImage before;
    game.runGameRoutine([&] { before = render->MakeFullScreenshot(); });
    ASSERT_EQ(before.width(), 640);
    ASSERT_EQ(before.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(before));

    // Cheapest real common armour item - same "derive from real data, don't hardcode an id" idiom
    // used throughout this file.
    ItemId cheapestArmorId = ITEM_NULL;
    for (const auto &[itemId, index] : buildPaperdollIndexByType(ITEM_TYPE_ARMOUR))
        if (index == 0)
            cheapestArmorId = itemId;
    ASSERT_NE(cheapestArmorId, ITEM_NULL);

    Item armor;
    armor.Reset();
    armor.itemId = cheapestArmorId;
    character.inventory.equip(ITEM_SLOT_ARMOUR, armor);

    game.tick(2); // Let the create-character screen redraw with the new equipment.

    RgbaImage after;
    game.runGameRoutine([&] { after = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(after));

    DollBoxChanges changed = countDollBoxChanges(before, after, kPartyCreationDollBox);

    MM_INFO("[DollPreview] doll-preview armour id {} ('{}'): changedInsideBox={} changedOutsideBox={}",
                 std::to_underlying(cheapestArmorId), pItemTable->items[cheapestArmorId].name,
                 changed.inside, changed.outside);

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2058", ec);
    dumpPng("test/output/jaj2058/before-equip.png", before);
    dumpPng("test/output/jaj2058/after-equip-armor.png", after);

    EXPECT_GT(changed.inside, 0) << "Equipping the overflowing armour item changed no pixels inside "
                                       "the doll-preview box - fixture didn't reproduce, check the pin above "
                                       "still resolves to a real armour texture.";
    EXPECT_EQ(changed.outside, 0) << "Equipping armour changed pixels OUTSIDE the doll-preview box - "
                                        "the clip regressed (or was never applied).";
}

// The founder reported equipped body armour changing the LEGS and FOOTWEAR too, not just
// the torso ("не просто лепить броню поверх фигуры") - measured (full LOD census + live-original
// canon comparison in the ticket's Linear comment) that no second body-sprite series exists anywhere
// in the retail data for the 22 create-character portraits, so a body-sprite substitution (the
// ticket's own headline hypothesis) is REFUTED by the evidence, not implemented here. The real bug:
// `Mm8DollBodyComplection` derived sex from `character.GetSexByVoice()` - a legacy MM7 voice-id
// table - instead of the already-corrected `character.uSex` field (`Party::Reset()` force-sets
// `uSex = SEX_FEMALE` for the default MM8 character specifically because that character's
// placeholder voice id reads MALE despite the art being a woman - see that assignment's own
// comment). MM8's default new-game character therefore resolved the MALE torso-only `item084v1`
// (119x144, meant to sit over a MALE body's own baked-in trousers, a dead end
// write-up) instead of the correct FEMALE full-length `item084v2` (100x252, paints its own matching
// legs+boots down to the floor) - exposing the body's own default clothed legs below a hem that
// should have reached the floor.
//
// The "below the hem" strip's start is derived from the CURRENT armour layer's own top edge
// (`ComputeMm8DollEquipmentLayers`' own computed `dstRect`, not a hardcoded pixel row) plus half the
// remaining distance down to the box's own floor - a torso-only garment (the pre-fix bug, ending
// well above this line regardless of its exact height) never reaches this far down, while any
// reasonably full-length garment (the post-fix, correct behaviour) still does.
//
// Threshold derivation (not from the head): a real-GL capture of this exact scenario measured
// 0.00% changed in this strip on the pre-fix code (nothing draws there at all) vs 4.28% post-fix;
// the live-original canon pair this ticket's AC1 uses for the same item
// (`project data{before,after}-equip-armor.png`, same
// midpoint-split method) measures 5.99% at the equivalent split. 2% sits comfortably between the
// buggy 0% and both real "fixed" measurements - see the ticket's Linear comment for the full table.
GAME_TEST(MM8, DrawMm8DollArmourCoversLegsBelowHem) {
    REQUIRE_MM8();

    // See DrawMm8DollRendersEquippedArmor above: this is the only skip condition - a blank capture
    // on any non-NullRenderer path is a genuine FAIL via assertFrameNotBlank, never a silent skip.
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer to capture - run non-headless (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2); // `goToInventory`'s own last tick updates state one frame before the render catches up.

    Character &character = pParty->pCharacters[0];

    RgbaImage before;
    game.runGameRoutine([&] { before = render->MakeFullScreenshot(); });
    ASSERT_EQ(before.width(), 640);
    ASSERT_EQ(before.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(before));

    // Cheapest real common armour item - same idiom used throughout this file.
    ItemId cheapestArmorId = ITEM_NULL;
    for (const auto &[itemId, index] : buildPaperdollIndexByType(ITEM_TYPE_ARMOUR))
        if (index == 0)
            cheapestArmorId = itemId;
    ASSERT_NE(cheapestArmorId, ITEM_NULL);

    Item armor;
    armor.Reset();
    armor.itemId = cheapestArmorId;
    character.inventory.equip(ITEM_SLOT_ARMOUR, armor);
    game.tick(2); // Let the inventory screen redraw with the new equipment.

    RgbaImage after;
    game.runGameRoutine([&] { after = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(after));

    // Derive the armour layer's own top edge (the "hem" the AC asks for, not hardcoded) the same
    // way DrawMm8DollEquipmentLayersComposition above does - a pure structural query, no GL needed,
    // and guaranteed not to silently drift from what DrawMm8Doll itself actually drew above.
    Mm8DollBodyLayout layout = ComputeMm8DollBodyLayout(character, kDollBox);
    ASSERT_NE(layout.body, nullptr) << "No doll body art for this portrait.";
    std::vector<Mm8DollEquipmentLayer> layers =
        ComputeMm8DollEquipmentLayers(character, layout.body, layout.bodyPos, layout.rhand, layout.rhandPos);
    const Mm8DollEquipmentLayer *armorLayer = nullptr;
    for (const Mm8DollEquipmentLayer &layer : layers)
        if (layer.kind == Mm8DollLayerKind::Armor)
            armorLayer = &layer;
    ASSERT_NE(armorLayer, nullptr) << "No armor layer computed - can't derive the hem boundary.";

    int hemTop = armorLayer->dstRect.y;
    int floorY = kDollBox.y + kDollBox.h;
    int midpoint = hemTop + (floorY - hemTop) / 2;
    ASSERT_LT(midpoint, floorY) << "Armour hem starts below the box floor - can't measure a strip.";

    int changedInStrip = 0;
    int totalInStrip = 0;
    for (int y = midpoint; y < floorY; y++) {
        for (int x = kDollBox.x; x < kDollBox.x + kDollBox.w; x++) {
            totalInStrip++;
            if (before[{x, y}] != after[{x, y}])
                changedInStrip++;
        }
    }
    ASSERT_GT(totalInStrip, 0);
    double changedFraction = 100.0 * changedInStrip / totalInStrip;

    MM_INFO("[DollHem] armour id {} ('{}'): hemTop={} midpoint={} floorY={} below-hem strip changed={:.2f}% ({}/{})",
                 std::to_underlying(cheapestArmorId), pItemTable->items[cheapestArmorId].name,
                 hemTop, midpoint, floorY, changedFraction, changedInStrip, totalInStrip);

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2561", ec);
    dumpPng("test/output/jaj2561/before-equip.png", before);
    dumpPng("test/output/jaj2561/after-equip-armor.png", after);

    // Threshold derivation: see this test's own leading comment.
    constexpr double kMinChangedFractionBelowHemPercent = 2.0;
    EXPECT_GT(changedFraction, kMinChangedFractionBelowHemPercent)
        << "Equipping armour changed too few pixels below its own hem - the legs/footwear below the "
           "garment still look like the unarmoured default (the bug: wrong complection -> "
           "wrong, too-short item texture variant selected).";
}

// Negative control for the test above - equipping a RING must NOT change the doll at all
// (confirmed live-original negative datapoint:
// `project data` is pixel-for-
// pixel identical to the pre-equip frame; `bRingsShownInCharScreen` is off by default in the real
// game, and `ComputeMm8DollEquipmentLayers` deliberately never handles ITEM_SLOT_RING). Without this,
// `DrawMm8DollArmourCoversLegsBelowHem` above would go green for the wrong reason too - a regression
// that made ANY equipped item repaint the whole doll (not just armour, correctly) would also pass it.
GAME_TEST(MM8, DrawMm8DollRingDoesNotChangeFigure) {
    REQUIRE_MM8();

    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer to capture - run non-headless (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);

    Character &character = pParty->pCharacters[0];

    RgbaImage before;
    game.runGameRoutine([&] { before = render->MakeFullScreenshot(); });
    ASSERT_EQ(before.width(), 640);
    ASSERT_EQ(before.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(before));

    // Cheapest real common ring - rings have no doll art at all, so
    // `buildPaperdollIndexByType` (which only indexes types WITH doll art) can't be reused here;
    // derive directly from the real item table instead of hardcoding an id.
    ItemId ringId = ITEM_NULL;
    for (ItemId id : pItemTable->items.indices()) {
        if (pItemTable->items[id].type == ITEM_TYPE_RING && pItemTable->items[id].rarity == RARITY_COMMON) {
            ringId = id;
            break;
        }
    }
    ASSERT_NE(ringId, ITEM_NULL) << "No RARITY_COMMON ring item found in real item data.";

    Item ring;
    ring.Reset();
    ring.itemId = ringId;
    character.inventory.equip(ITEM_SLOT_RING1, ring);
    game.tick(2);

    RgbaImage after;
    game.runGameRoutine([&] { after = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(after));

    DollBoxChanges changed = countDollBoxChanges(before, after, kDollBox);

    MM_INFO("[DollHem] ring id {} ('{}'): changedInsideBox={}",
                 std::to_underlying(ringId), pItemTable->items[ringId].name, changed.inside);

    EXPECT_EQ(changed.inside, 0) << "Equipping a ring changed the doll - the real original doesn't "
                                       "render rings on this screen (confirmed negative "
                                       "datapoint), so this is a real regression, not a fix.";
}

// The main-menu Load Game screen was showing MM7's real "lsave640.pcx" banner (icons.lod
// ships an MM7 leftover under that exact name) plus a "pending" missing-texture placeholder next to
// the LOAD button (the scrollbar thumb, "con_x", doesn't exist under MM8's icons.lod at all). Both
// symptoms are pixel-provable without a golden corpus: 1) the captured frame's banner region should
// match the MM8-native background asset decoded directly through the same asset manager call the
// fix uses (`getImage_ColorKeyFromEnglishDLOD("lsave640")`) - proves the RIGHT background is in use,
// not just "a" background; 2) no pixel anywhere in frame should match the "pending" placeholder's
// distinctive cyan/red color - proves no missing-texture fallback is visible. Pre-fix (`git stash`
// the UISaveLoad.cpp changes), this test FAILs both ways: banner mismatch ~100%, and a nonzero
// placeholder-pixel count. See
//
// Also covers two follow-ups that were filed but deliberately not fixed:
// 3) the "LOAD GAME" header + LOAD/CANCEL button-face art must actually be drawn on screen (not dead
// code behind a stale `GetCurrentMenuID() != MENU_SAVELOAD` gate); 4) the CANCEL button's click
// hitbox must coincide with where the real MM8 art draws it, proven via a real synthetic click at a
// point that's only inside the *new* hitbox. See
GAME_TEST(MM8, LoadGameScreenUsesMm8Assets) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.goToMainMenu();
    game.tick(3);
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(5);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2081", ec);
    dumpPng("test/output/jaj2081/live_loadgame_screen.png", frame);

    // 1) Banner region matches the real MM8 background asset, not the MM7 leftover in icons.lod.
    // Sampled over the banner box only (y < 130) - everything below that is overdrawn by the save
    // list / buttons, which this asset (deliberately) doesn't bake text into (see the KB doc's
    // "residual" section - that's a separate, already-filed gap, not what this test gates).
    ASSERT_TRUE(assets->hasEnglishDLodEntry("lsave640")) << "MM8 install is missing EnglishD.lod's "
                                                             "'lsave640' entry - can't compare.";
    std::shared_ptr<GraphicsImage> mm8Background = assets->getImage_ColorKeyFromEnglishDLOD("lsave640");
    ASSERT_NE(mm8Background, nullptr);
    const RgbaImage &bg = mm8Background->rgba();
    ASSERT_EQ(bg.width(), 640);
    ASSERT_EQ(bg.height(), 480);

    constexpr double kThreshold = 50.0; // default anti-aliasing and gamma-ignore band of the pixel diff.
    constexpr int kBannerBottom = 130;
    int bannerChanged = 0, bannerTotal = 0;
    for (int y = 0; y < kBannerBottom; y++) {
        for (int x = 0; x < frame.width(); x++) {
            Color a = frame[{x, y}];
            Color b = bg[{x, y}];
            double dr = static_cast<double>(a.r) - b.r, dg = static_cast<double>(a.g) - b.g, db = static_cast<double>(a.b) - b.b;
            bannerTotal++;
            if (std::sqrt(dr * dr + dg * dg + db * db) > kThreshold)
                bannerChanged++;
        }
    }
    double bannerChangedPct = 100.0 * bannerChanged / bannerTotal;
    EXPECT_LT(bannerChangedPct, 5.0) << "Banner region (" << bannerChanged << "/" << bannerTotal
        << " = " << bannerChangedPct << "%) doesn't match the real MM8 background asset - "
           "screen is likely showing MM7's 'lsave640.pcx' leftover from icons.lod instead.";

    // 2) No "pending" missing-texture placeholder anywhere in frame (distinctive cyan/red, measured
    // against the real captured placeholder in this ticket's own repro: r<60, g>180, b>180 - MM8's
    // real art is warm-toned throughout, so this signature doesn't false-positive on real content).
    int placeholderPixels = 0;
    for (Color c : frame.pixels())
        if (c.r < 60 && c.g > 180 && c.b > 180)
            placeholderPixels++;
    EXPECT_EQ(placeholderPixels, 0) << "Found " << placeholderPixels << " pixels matching the "
        "'pending' missing-texture placeholder color - some asset this screen needs isn't resolving "
        "(check icons.lod/EnglishD.lod asset names against UISaveLoad.cpp).";

    // 3) "LOAD GAME" header + LOAD/CANCEL button-face art is actually drawn on screen, not
    // just present in a `GUIWindow_Load::Update()` branch that never executes (real, pre-existing gap:
    // `GetCurrentMenuID() != MENU_SAVELOAD` is permanently false for this screen - see
    // Reuses the same pixel-diff-vs-
    // bare-background technique as the banner check above, just inverted: if the overlay never renders,
    // these regions are pixel-identical to the raw background asset (nothing composited on top).
    auto regionDiffPct = [&](int x0, int y0, int w, int h) {
        int changed = 0, total = 0;
        for (int y = y0; y < y0 + h; y++) {
            for (int x = x0; x < x0 + w; x++) {
                Color a = frame[{x, y}];
                Color b = bg[{x, y}];
                double dr = static_cast<double>(a.r) - b.r, dg = static_cast<double>(a.g) - b.g, db = static_cast<double>(a.b) - b.b;
                total++;
                if (std::sqrt(dr * dr + dg * dg + db * db) > kThreshold)
                    changed++;
            }
        }
        return 100.0 * changed / total;
    };

    ASSERT_TRUE(assets->hasEnglishDLodEntry("bu_loadu"));
    ASSERT_TRUE(assets->hasEnglishDLodEntry("bt_loadu"));
    ASSERT_TRUE(assets->hasEnglishDLodEntry("bt_cnclu"));
    std::shared_ptr<GraphicsImage> headerAsset = assets->getImage_ColorKeyFromEnglishDLOD("bu_loadu");
    std::shared_ptr<GraphicsImage> loadAsset = assets->getImage_ColorKeyFromEnglishDLOD("bt_loadu");
    std::shared_ptr<GraphicsImage> cancelAsset = assets->getImage_ColorKeyFromEnglishDLOD("bt_cnclu");
    ASSERT_NE(headerAsset, nullptr);
    ASSERT_NE(loadAsset, nullptr);
    ASSERT_NE(cancelAsset, nullptr);

    // Drawn at the same absolute coordinates GUIWindow_Load::Update() uses for the MM8 main-menu path.
    double headerDiffPct = regionDiffPct(77, 139, headerAsset->width(), headerAsset->height());
    EXPECT_GT(headerDiffPct, 5.0) << "\"LOAD GAME\" header region (" << headerDiffPct << "% changed vs "
        "bare background) looks like it's not being drawn - the header overlay text is missing.";

    double loadLabelDiffPct = regionDiffPct(343, 380, loadAsset->width(), loadAsset->height());
    EXPECT_GT(loadLabelDiffPct, 5.0) << "LOAD button label region (" << loadLabelDiffPct << "% changed "
        "vs bare background) looks like it's not being drawn.";

    double cancelLabelDiffPct = regionDiffPct(457, 380, cancelAsset->width(), cancelAsset->height());
    EXPECT_GT(cancelLabelDiffPct, 5.0) << "CANCEL button label region (" << cancelLabelDiffPct << "% "
        "changed vs bare background) looks like it's not being drawn.";

    // 4) the CANCEL click hitbox coincides with where the real MM8 art actually draws the
    // button (absolute {457,380}, see above), not the old MM7-tuned position. Real synthetic click at
    // a point that's inside the new/correct hitbox but OUTSIDE the old MM7-tuned one (which was
    // {432,362}-{538,403} in absolute screen coordinates) - exercises the whole input pipeline rather
    // than inspecting GUIButton::rect directly, so it also proves the *visible* button actually
    // responds to a click at its own drawn position, not just that some internal rect moved.
    ASSERT_EQ(GetCurrentMenuID(), MENU_SAVELOAD) << "Expected to still be on the Load Game screen.";
    game.pressAndReleaseButton(BUTTON_LEFT, 550, 395);
    game.tick(5);
    EXPECT_EQ(GetCurrentMenuID(), MENU_MAIN) << "Clicking at the real MM8 CANCEL button's drawn "
        "position didn't return to the main menu - click hitbox doesn't cover where the "
        "button is actually drawn.";
}

// The in-game Save Game screen (`GUIWindow_Save`, reached from the ESC pause menu's
// "GameMenu_SaveGame" button) had zero `gameType()` gating at all - unlike its sibling
// `GUIWindow_Load` (already fixed), it requested "save_up"/"LS_saveU"/"LS_saveD"/
// "x_u"/"x_d" verbatim under MM8 too, none of which exist in MM8's icons.lod, so the SAVE Game
// header + SAVE/CANCEL buttons all rendered as the "pending" missing-texture placeholder. Real
// asset names confirmed via a live `LodTool ls` of a real MM8 install's EnglishD.lod: "bu_saveu"
// (header), "bt_saveu"/"bt_saveh"/"bt_saved" (SAVE button), "bt_cnclu"/"bt_cnclh"/"bt_cncld"
// (CANCEL button, shared with GUIWindow_Load). Reuses the same "no pending-placeholder pixels
// anywhere in frame" idiom as `LoadGameScreenUsesMm8Assets` check 2 - pre-fix (`git stash` the
// UISaveLoad.cpp changes) this FAILs with a nonzero placeholder-pixel count.
GAME_TEST(MM8, SaveGameScreenUsesMm8Assets) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    // Harmless backstop, see ShopLearnSkillsSelection's comment above - else it would
    // still be the active window when the ESC key below is meant to open the pause menu instead.
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_SAVEGAME) << "Expected to be on the in-game Save Game screen.";

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2162", ec);
    dumpPng("test/output/jaj2162/live_savegame_screen.png", frame);

    // The real MM8-native SAVE/CANCEL/header assets must actually resolve (not fall back to the
    // "pending" placeholder texture themselves).
    ASSERT_TRUE(assets->hasEnglishDLodEntry("bu_saveu"));
    ASSERT_TRUE(assets->hasEnglishDLodEntry("bt_saveu"));
    ASSERT_TRUE(assets->hasEnglishDLodEntry("bt_cnclu"));
    ASSERT_NE(assets->getImage_ColorKeyFromEnglishDLOD("bu_saveu"), nullptr);
    ASSERT_NE(assets->getImage_ColorKeyFromEnglishDLOD("bt_saveu"), nullptr);
    ASSERT_NE(assets->getImage_ColorKeyFromEnglishDLOD("bt_cnclu"), nullptr);

    // No "pending" missing-texture placeholder anywhere in frame (same distinctive cyan/red
    // signature as LoadGameScreenUsesMm8Assets: r<60, g>180, b>180) - EXCEPT the world-HUD's own
    // top-left command-icon click-flash glyph, which has no confirmed MM8
    // asset and is a real, separately-tracked, still-open gap unrelated to GUIWindow_Save
    // (confirmed unfixed, outside this test's scope, and it renders behind
    // every in-game screen, not just Save). Measured bbox in a live capture: x=[8,60] y=[29,59] -
    // excluded with margin, everything else in frame still gates.
    constexpr int kKnownGlyphX0 = 0, kKnownGlyphY0 = 0, kKnownGlyphX1 = 70, kKnownGlyphY1 = 70;
    int placeholderPixels = 0;
    for (int y = 0; y < frame.height(); y++) {
        for (int x = 0; x < frame.width(); x++) {
            if (x >= kKnownGlyphX0 && x < kKnownGlyphX1 && y >= kKnownGlyphY0 && y < kKnownGlyphY1)
                continue;
            Color c = frame[{x, y}];
            if (c.r < 60 && c.g > 180 && c.b > 180)
                placeholderPixels++;
        }
    }
    EXPECT_EQ(placeholderPixels, 0) << "Found " << placeholderPixels << " pixels matching the "
        "'pending' missing-texture placeholder color outside the known HUD glyph region - "
        "some asset this screen needs isn't resolving (check icons.lod/EnglishD.lod asset names "
        "against UISaveLoad.cpp's GUIWindow_Save).";
}

// The in-game Save/Load screens (reached from the ESC pause menu, as opposed to the
// main-menu Load screen) drew MM7's small floating "loadsave" panel
// at {8,8} instead of a full-screen background, leaving the ESC menu/world HUD visible behind it
// and the list/scrollbar/thumbnail/buttons at MM7-tuned coordinates that don't match MM8's real
// art. Root cause + full measurement method:
// Both screens now share the SAME full-screen "lsave640" background the main-menu Load screen
// already uses (confirmed via a live `LodTool ls` - no distinct in-game variant exists), with the
// list/scrollbar/thumbnail/buttons repositioned to that asset's real measured layout (10 visible
// rows, not MM7's 7).
//
// This locks: 1) the background resolves to the real MM8 asset (not a placeholder); 2) zero
// "pending"-placeholder pixels ANYWHERE in frame - the pre-fix code's small panel left the ESC
// menu/HUD glyph visible around it, this full-screen background now covers all of it,
// so (unlike the pre-fix SaveGameScreenUsesMm8Assets test) no exclusion box is needed; 3) the
// CANCEL button's click hitbox coincides with where the art is actually drawn (a real synthetic
// click, not a `GUIButton::rect` inspection).
//
// NOTE: this screen is shown via `Menu::MenuLoop()`, a nested blocking loop - transitioning into
// it and having the render settle takes several ticks (measured live: the frame is still showing
// the previous GameMenu screen for ~1-2 ticks after `current_screen_type` has already flipped),
// so this uses a generous tick count after each click rather than the smaller counts that suffice
// for the main-menu's per-tick state machine.
GAME_TEST(MM8, InGameSaveScreenUsesMm8Layout) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    game.pressGuiButton("GameMenu_SaveGame");
    game.moveMouse(5, 5);
    game.tick(8);
    ASSERT_EQ(current_screen_type, SCREEN_SAVEGAME) << "Expected to be on the in-game Save Game screen.";

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2553", ec);
    dumpPng("test/output/jaj2553/live_ingame_save_screen.png", frame);

    // 1) Full-screen background resolves to the real MM8 asset - sampled over a band untouched by
    // dynamic content (the list/thumbnail/buttons all sit below y=130, same b the own
    // banner check uses).
    ASSERT_TRUE(assets->hasEnglishDLodEntry("lsave640")) << "MM8 install is missing EnglishD.lod's "
                                                             "'lsave640' entry - can't compare.";
    std::shared_ptr<GraphicsImage> mm8Background = assets->getImage_ColorKeyFromEnglishDLOD("lsave640");
    ASSERT_NE(mm8Background, nullptr);
    const RgbaImage &bg = mm8Background->rgba();
    constexpr double kThreshold = 50.0;
    constexpr int kBannerBottom = 130;
    int bannerChanged = 0, bannerTotal = 0;
    for (int y = 0; y < kBannerBottom; y++) {
        for (int x = 0; x < frame.width(); x++) {
            Color a = frame[{x, y}];
            Color b = bg[{x, y}];
            double dr = static_cast<double>(a.r) - b.r, dg = static_cast<double>(a.g) - b.g, db = static_cast<double>(a.b) - b.b;
            bannerTotal++;
            if (std::sqrt(dr * dr + dg * dg + db * db) > kThreshold)
                bannerChanged++;
        }
    }
    double bannerChangedPct = 100.0 * bannerChanged / bannerTotal;
    EXPECT_LT(bannerChangedPct, 5.0) << "Banner region (" << bannerChangedPct << "% changed) doesn't "
        "match the real MM8 background asset - screen may still be using the old small MM7 panel.";

    // 2) Zero "pending" placeholder pixels ANYWHERE - the full-screen background now covers the
    // ESC menu and the world-HUD glyph that the pre-fix small-panel version left visible.
    int placeholderPixels = 0;
    for (Color c : frame.pixels())
        if (c.r < 60 && c.g > 180 && c.b > 180)
            placeholderPixels++;
    EXPECT_EQ(placeholderPixels, 0) << "Found " << placeholderPixels << " pixels matching the "
        "'pending' missing-texture placeholder color - the full-screen background should cover "
        "everything behind this screen now.";

    // 3) CANCEL hitbox coincides with the drawn button (real synthetic click, not rect inspection).
    ASSERT_TRUE(assets->hasEnglishDLodEntry("bt_cnclu"));
    std::shared_ptr<GraphicsImage> cancelAsset = assets->getImage_ColorKeyFromEnglishDLOD("bt_cnclu");
    ASSERT_NE(cancelAsset, nullptr);
    Pointi cancelCenter = {457 + cancelAsset->width() / 2, 380 + cancelAsset->height() / 2};
    game.pressAndReleaseButton(BUTTON_LEFT, cancelCenter.x, cancelCenter.y);
    game.tick(5);
    EXPECT_EQ(current_screen_type, SCREEN_MENU) << "Clicking at the real MM8 CANCEL button's drawn "
        "position (" << cancelCenter.x << "," << cancelCenter.y << ") didn't return to the pause menu.";
}

// Same fix, in-game Load Game path (reached from the ESC menu's "LOAD GAME" button).
// See InGameSaveScreenUsesMm8Layout's comment above for the shared background/root-cause context
// and the tick-count note.
GAME_TEST(MM8, InGameLoadScreenUsesMm8Layout) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    game.pressGuiButton("GameMenu_LoadGame");
    game.moveMouse(5, 5);
    game.tick(8);
    ASSERT_EQ(current_screen_type, SCREEN_LOADGAME) << "Expected to be on the in-game Load Game screen.";

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2553", ec);
    dumpPng("test/output/jaj2553/live_ingame_load_screen.png", frame);

    ASSERT_TRUE(assets->hasEnglishDLodEntry("lsave640"));
    std::shared_ptr<GraphicsImage> mm8Background = assets->getImage_ColorKeyFromEnglishDLOD("lsave640");
    ASSERT_NE(mm8Background, nullptr);
    const RgbaImage &bg = mm8Background->rgba();
    constexpr double kThreshold = 50.0;
    constexpr int kBannerBottom = 130;
    int bannerChanged = 0, bannerTotal = 0;
    for (int y = 0; y < kBannerBottom; y++) {
        for (int x = 0; x < frame.width(); x++) {
            Color a = frame[{x, y}];
            Color b = bg[{x, y}];
            double dr = static_cast<double>(a.r) - b.r, dg = static_cast<double>(a.g) - b.g, db = static_cast<double>(a.b) - b.b;
            bannerTotal++;
            if (std::sqrt(dr * dr + dg * dg + db * db) > kThreshold)
                bannerChanged++;
        }
    }
    double bannerChangedPct = 100.0 * bannerChanged / bannerTotal;
    EXPECT_LT(bannerChangedPct, 5.0) << "Banner region (" << bannerChangedPct << "% changed) doesn't "
        "match the real MM8 background asset - screen may still be using the old small MM7 panel.";

    int placeholderPixels = 0;
    for (Color c : frame.pixels())
        if (c.r < 60 && c.g > 180 && c.b > 180)
            placeholderPixels++;
    EXPECT_EQ(placeholderPixels, 0) << "Found " << placeholderPixels << " pixels matching the "
        "'pending' missing-texture placeholder color - the full-screen background should cover "
        "everything behind this screen now.";

    // Hitbox check: click slot row 0 (selects it), then CANCEL - both at their drawn positions.
    ASSERT_TRUE(assets->hasEnglishDLodEntry("bt_cnclu"));
    std::shared_ptr<GraphicsImage> cancelAsset = assets->getImage_ColorKeyFromEnglishDLOD("bt_cnclu");
    ASSERT_NE(cancelAsset, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, 78 + 190 / 2, 204 + 21 / 2);
    game.tick(3);
    EXPECT_EQ(saveLoadMenu()->selectedSlotIndex(), 0) << "Clicking slot row 0 at its drawn position "
        "(78,204)-(268,225) didn't select it - hitbox doesn't match the drawn row.";

    Pointi cancelCenter = {457 + cancelAsset->width() / 2, 380 + cancelAsset->height() / 2};
    game.pressAndReleaseButton(BUTTON_LEFT, cancelCenter.x, cancelCenter.y);
    game.tick(5);
    EXPECT_EQ(current_screen_type, SCREEN_MENU) << "Clicking at the real MM8 CANCEL button's drawn "
        "position (" << cancelCenter.x << "," << cancelCenter.y << ") didn't return to the pause menu.";
}

// Dagger Wound Island's starting village terrain rendered as a solid teal "missing
// texture" placeholder (TileTable's global id-0 sentinel, textureName == "pending") over a large
// visible area right at the default new-game camera position. Root-caused to two independent bugs:
//  1. `tilesetForSeason` (Seasons.cpp) reskinned MM8 grass to snow/dirt by month, an MM7-only
//     mechanic - MM8's tropical island never does this in the retail exe (see
//     project data, a fresh new game showing plain grass).
//  2. Some real MM8 map data encodes a handful of terrain cells (typically near decorations) with
//     a reserved/unused local tile id that resolves to the "pending" sentinel instead of a real
//     tile - `OutdoorTerrain::recalculateTransitions` now substitutes the majority neighboring
//     tileset instead of leaving the placeholder in place.
// This is a regression guard for both: asserts no terrain cell within a wide radius of the
// starting spawn resolves to the "pending" sentinel (TILESET_INVALID). RED on pre-fix master.
GAME_TEST(MM8, StartingIslandTerrainHasNoPlaceholderTiles) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_GT(pParty->pCharacters.size(), 0);

    Pointi gSpawn = worldToGrid(pParty->pos);

    std::vector<Pointi> placeholderCells;
    for (int dy = -60; dy <= 60; dy++) {
        for (int dx = -60; dx <= 60; dx++) {
            int gx = gSpawn.x + dx, gy = gSpawn.y + dy;
            if (gx < 0 || gx >= 127 || gy < 0 || gy >= 127)
                continue;
            const TileData &td = pOutdoor->pTerrain.tileDataByGrid(Pointi(gx, gy));
            if (td.tileset == TILESET_INVALID)
                placeholderCells.push_back(Pointi(gx, gy));
        }
    }

    std::string cellsDesc;
    for (Pointi cell : placeholderCells)
        cellsDesc += fmt::format("({},{}) ", cell.x, cell.y);
    EXPECT_TRUE(placeholderCells.empty())
        << "Found " << placeholderCells.size() << " terrain cell(s) resolving to the missing-"
           "texture placeholder near the starting spawn: " << cellsDesc;

    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        return; // Pixel-level check below needs a real GL framebuffer.

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);

    // Evidence dump - always written (pass or fail), same idiom as the other evidence dumps.
    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2080", ec);
    Blob framePng = png::encode(frame);
    std::ofstream frameOut("test/output/jaj2080/starting-island-frame.png", std::ios::binary);
    frameOut.write(reinterpret_cast<const char *>(framePng.data()), static_cast<std::streamsize>(framePng.size()));

    // Colorkey/placeholder sanity check on the actual rendered frame: the ground band (below the
    // horizon, above the HUD) should not be a large solid expanse of either the "pending" texture's
    // own bright teal colorkey (colorTable.TealMask == (0,255,255)), or solid black - the latter is
    // what a resolved-but-unbound terrain texture array unit renders as (see OpenGLRenderer.cpp's
    // DrawOutdoorTerrain unit-0-reserved-for-water fix; this one was caught only by eyeballing
    // a captured frame, not via this test).
    //
    // The teal band is RELATIONAL, not absolute. It used to be `r < 10 && g > 245 && b > 245`,
    // calibrated against the DECODED asset (TealMask is exactly (0,255,255)) - but the RENDERED
    // placeholder ground is fog- and light-attenuated to about, outside that band on
    // every single pixel. A measurement put this gate at 1988/204800 teal px on a ground
    // that was 100 % broken placeholder: it would have passed. The relational form below keys on the
    // hue relation that survives attenuation (green and blue both far above red, and near each other),
    // and was checked to fail
    // on a build with broken ground.
    int tealPixels = 0, blackPixels = 0, totalGroundPixels = 0;
    for (int y = 40; y < 360; y++) {
        for (int x = 0; x < frame.width(); x++) {
            Color c = frame[{x, y}];
            totalGroundPixels++;
            int r = c.r, g = c.g, b = c.b;
            if (g - r > 50 && b - r > 50 && (g > b ? g - b : b - g) < 15)
                tealPixels++;
            if (c.r < 15 && c.g < 15 && c.b < 15)
                blackPixels++;
        }
    }
    EXPECT_LT(tealPixels, totalGroundPixels / 20)
        << "Rendered frame is dominated by the placeholder colorkey teal (" << tealPixels << "/"
        << totalGroundPixels << " sampled pixels, fog-tolerant relational band (g-r)>50 && (b-r)>50 "
           "&& |g-b|<15) - terrain is still showing missing-texture tiles.";
    EXPECT_LT(blackPixels, totalGroundPixels / 20)
        << "Rendered frame is dominated by solid black (" << blackPixels << "/" << totalGroundPixels
        << " sampled pixels) - a terrain texture array unit is likely unbound.";
}

GAME_TEST(MM8, StartingIslandNoUnexpectedHiredCompanion) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_GT(pParty->pCharacters.size(), 0);

    // A fresh MM8 game is solo, no pre-hired companion (confirmed against the real
    // retail game - project data has party_size: 1 and no
    // hired-NPC HUD banner anywhere in frame). `UIPartyCreation.cpp`'s `PartyCreationUI_Loop` used
    // to unconditionally force-hire NPC index 3 as "Lady Margaret" - a real MM6/7 starting-
    // companion mechanic that doesn't apply to MM8, whose own npcdata.txt has an unrelated NPC
    // ("Elgar Fellmoon") at that same index - which rendered as an unexplained giant portrait
    // floating over the 3D scene from the very first frame (`GameUI_DrawHiredNPCs`), diagnosed as
    // the founder's reported "sign" glitch.
    FlatHirelings hirelings;
    hirelings.Prepare();
    EXPECT_EQ(hirelings.Size(), 0u)
        << "A fresh MM8 game should start with zero hired companions/followers, found "
        << hirelings.Size() << " (first: " << hirelings.Get(0)->name << ")";

    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        return; // Pixel-level check below needs a real GL framebuffer.

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2097", ec);
    Blob framePng = png::encode(frame);
    std::ofstream frameOut("test/output/jaj2097/spawn-frame.png", std::ios::binary);
    frameOut.write(reinterpret_cast<const char *>(framePng.data()), static_cast<std::streamsize>(framePng.size()));

    // Pixel-level check scoped to the exact box the hired-NPC HUD banner draws into if this class
    // of bug ever regresses: `pHiredNPCsIconsOffsetsX/Y[0]` in UIGame.cpp is, sized to
    // the real MM8 portrait asset for NPC index 3 - queried live (not a hardcoded texture id), so
    // this box tracks reality even if MM8's own data ever changes who sits at that index. Before
    // the fix this box is dominated by skin-tone pixels (a face portrait); after the fix nothing
    // is drawn there at all, so the box just shows ordinary sky/tree/terrain content.
    std::shared_ptr<GraphicsImage> portrait = assets->getImage_ColorKey(npcPortraitTextureName(pNPCStats->pNPCData[3].portraitId));
    ASSERT_NE(portrait, nullptr);
    const int boxX = 489, boxY = 152;
    int fleshPixels = 0, totalPixels = 0;
    for (int y = boxY; y < std::min(boxY + portrait->height(), frame.height()); y++) {
        for (int x = boxX; x < std::min(boxX + portrait->width(), frame.width()); x++) {
            Color c = frame[{x, y}];
            totalPixels++;
            if (c.r > 120 && c.g >= 60 && c.g <= 200 && c.b < 170 && c.r > c.g && c.g > c.b)
                fleshPixels++;
        }
    }
    ASSERT_GT(totalPixels, 0);
    EXPECT_LT(fleshPixels, totalPixels / 4)
        << "Hired-NPC HUD banner box (" << boxX << "," << boxY << "," << portrait->width() << "x"
        << portrait->height() << ") is dominated by skin-tone pixels (" << fleshPixels << "/"
        << totalPixels << ") - an unexpected companion portrait is rendering over the 3D scene.";
}

// The founder's third "dialogue still wrong" report is the tier-A peasant, i.e. the one
// actor class the fix and test both missed. `Engine::_461103_load_level_sub()`'s decompiled
// MONSTER_TIER_A skip ran BEFORE the isPeasant promotion, and in real MM8 each species' lowest tier
// IS its "<Species> Peasant" variant (Lizardman Peasant is monsters.txt id 1) - so on out01 alone,
// 62 of 92 clickable actors (11 of them id-1 Lizardman Peasants near spawn) kept npcId == 0 and
// clicked into the branchless catch-phrase strip over the 3D view instead of the dedicated dialogue
// screen. The original contradicts that skip for MM8: EnglishT.lod's npcdata.txt ships dedicated
// "<Species> Peasant" portrait-template rows 516-527 for exactly these ids. Same shape as
// LizardmanPeasantOpensDedicatedDialogueScreen above, but pinned to monster id 1 (tier A).
GAME_TEST(MM8, TierALizardmanPeasantAlsoOpensDedicatedDialogueScreen) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_DAGGER_WOUND_ISLAND);

    // Viewport.cpp definitions with no header declaration (same idiom as Indoor.cpp:1463).
    extern bool CanInteractWithActor(int id);

    std::vector<Actor *> peasantCrowd;
    for (size_t i = 0; i < pActors.size(); i++) {
        Actor &actor = pActors[i];
        if (std::to_underlying(actor.monsterInfo.id) != 1 || actor.group == 0)
            continue; // Real monster id 1 = "Lizardman Peasant", MONSTER_TIER_A - the founder's click.
        if (!CanInteractWithActor(i))
            continue;
        peasantCrowd.push_back(&actor);
    }
    ASSERT_GT(peasantCrowd.size(), 0u)
        << "out01 places no clickable tier-A 'Lizardman Peasant' crowd members - measured live on "
           "master there were 11; if this regresses to zero the founder's frame can't reproduce here.";

    // The actual root-cause fix: the tier-A skip must not preempt the peasant promotion.
    int promotedCount = std::ranges::count_if(peasantCrowd, [](Actor *a) { return a->npcId != 0; });
    EXPECT_EQ(promotedCount, static_cast<int>(peasantCrowd.size()))
        << promotedCount << "/" << peasantCrowd.size() << " tier-A Lizardman Peasant actors were "
        "promoted to an individual NPCData record - the rest would fall through to the catch-phrase/"
        "branchless-dialogue strip the founder screenshotted instead of the dedicated dialogue screen.";

    Actor *lizardmanPeasant = peasantCrowd.front();
    ASSERT_NE(lizardmanPeasant->npcId, 0);
    ASSERT_EQ(monsterTierForMonsterId(lizardmanPeasant->monsterInfo.id), MONSTER_TIER_A);

    // Same call InteractWithActor()/Game_StartDialogue() make once npcId is non-zero(/
    // LizardmanPeasantOpensDedicatedDialogueScreen idiom for driving dialogue headlessly).
    initializeNPCDialogue(lizardmanPeasant->npcId, false, lizardmanPeasant);
    game.tick(3);

    ASSERT_EQ(current_screen_type, SCREEN_NPC_DIALOGUE) << "Dedicated NPC dialogue screen did not engage.";
    ASSERT_NE(pDialogueWindow, nullptr);
    NPCData *npc = getNPCData(lizardmanPeasant->npcId);
    ASSERT_NE(npc, nullptr);
    EXPECT_FALSE(npc->name.empty()) << "Promoted tier-A NPC has no name - the sidebar's nameplate would be blank.";
    EXPECT_EQ(npc->portraitId, 800u)
        << "Promoted Lizardman Peasant must resolve to npc0800 ('Lizardman Peasant' template row).";

    // The original speaks these NPCs their monster group's catch-phrase line inside
    // the dialogue's message panel (community-documented "generic villagers can be clicked to
    // talk" flavor text). The UIDialogue fallback feeds exactly this string into the panel -
    // assert it exists for this actor, else the panel would collapse empty again.
    ASSERT_LT(lizardmanPeasant->group, pNPCStats->pGroups.size());
    unsigned groupIdx = pNPCStats->pGroups[lizardmanPeasant->group];
    EXPECT_LT(groupIdx, pNPCStats->pCatchPhrases.size());
    EXPECT_FALSE(pNPCStats->pCatchPhrases[groupIdx].empty())
        << "Tier-A Lizardman Peasant's group has no catch-phrase - the dialogue message panel "
           "would render empty, diverging from the original.";

    // Real-GL evidence frame for the whole-screen canon comparison against the original capture,
    // skips cleanly under
    // NullRenderer like every other eyes-on capture in this file.
    if (dynamic_cast<NullRenderer *>(render) == nullptr) {
        RgbaImage frame;
        game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
        ASSERT_TRUE(assertFrameNotBlank(frame));

        std::error_code ec;
        std::filesystem::create_directories("test/output/jaj2376", ec);
        Blob png = png::encode(frame);
        std::ofstream f("test/output/jaj2376/tier-a-peasant-dialogue-screen.png", std::ios::binary);
        f.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
    }

    // Close returns to exploration (real Escape path, DialogueEnding() + SCREEN_GAME).
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_GAME);
    EXPECT_EQ(pDialogueWindow, nullptr);
}

// The in-game ESC/Options/Controls/Video menu family (GUIWindow_GameMenu,
// GUIWindow_GameOptions, GUIWindow_GameVideoOptions, GUIWindow_GameKeyBindings) had zero
// gameType() gating - every asset name requested is MM7-shaped and resolves to the "pending"
// placeholder against real MM8 data. Proves every MM8-gated name this ticket
// root-caused is a genuine entry in the real install's archives (see
// for how each real name was found - dimensions cross-checked
// against the on-screen layout, and the button textures' baked-in text decoded and eyeballed,
// e.g. "bt_loagd" reads "LOAD GAME"). Live 4-screen capture + eyes-on review was also done for
// this ticket (see the Linear comment) but isn't baked into this test: `AssetsManager::images`
// is a single global cache keyed by name only, and this ticket's manual runs found it can
// intermittently return an already-cached placeholder image for one of these exact names when
// run very late in a long sequential `MM8.*` suite - reproduces only in that full-suite context,
// never standalone, and the same cache is shared by every other already-landed MM8-asset fix in
// this file - a pre-existing AssetsManager/test-isolation fragility, not something introduced or
// fixable by this ticket's asset-name-mapping fix.
GAME_TEST(MM8, GameMenuAssetsResolveRealMm8Names) {
    REQUIRE_MM8();

    // EnglishD.lod has no "pending" placeholder entry of its own (only icons.lod does - confirmed
    // via `LodTool ls`), so a missing EnglishD.lod name resolves to nullptr, not a visible glyph -
    // `hasEnglishDLodEntry` (a direct archive-membership check, same one the loaders use) is the
    // right existence proof here, not a placeholder-image comparison.
    for (const char *name : {
        "options", "optkb", "optvid", "controlbg",       // full-screen backgrounds
        // ESC menu buttons - "_u" (up/idle), the resting-screen state draws
        // persistently. "_h"/"_d" also exist and are loaded/verified separately by
        // GAME_TEST(MM8, ButtonFrameRegistryAssetsAreRealAndDistinct) - not
        // duplicated in this list to avoid keeping two hardcoded name tables in sync.
        "bt_newu", "bt_loagu", "bu_saveu", "bt_contu", "bt_quitu", "bu_rtrnu",
        "bt_p1h", "bt_p2h",                               // Controls-remap page tabs
        "bl_blspd", "bl_coltd", "bl_tintd",               // Video-options checkboxes
        // Controls screen - turn-speed/toggle "_u"/"_d" pairs and CONFIGURE KEYBOARD/
        // VIDEO OPTIONS/RETURN's "_u"/"_h"/"_d" triples are loaded/verified separately by
        // ButtonFrameRegistryAssetsAreRealAndDistinct, same "avoid 2 hardcoded name tables"
        // convention as the ESC menu buttons above - only the 4 persistent captions (not part of
        // that button-family registry) are checked here.
        "bl_turn", "bl_sound", "bl_music", "bl_voice",    // Controls screen persistent captions
    }) {
        EXPECT_TRUE(assets->hasEnglishDLodEntry(name)) << name << " missing from this MM8 install's EnglishD.lod.";
    }
    for (const char *name : {"ar_lt_up", "ar_rt_up", "convol00", "convol90"}) {
        EXPECT_TRUE(assets->hasIconsLodEntry(name)) << name << " missing from this MM8 install's icons.lod.";
    }
}

// verification follow-up: the archive-existence test above doesn't prove the fixed names
// actually render on screen with no leftover "pending" placeholder glyph - this drives the real
// ESC -> Options -> Controls-remap / Video-options navigation with real synthetic input and
// live-captures each screen, same idiom as LoadGameScreenUsesMm8Assets.
GAME_TEST(MM8, GameMenuScreensRenderRealMm8Assets) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2121", ec);

    auto captureAndCheck = [&](const std::string &label) {
        RgbaImage frame;
        game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
        ASSERT_EQ(frame.width(), 640);
        ASSERT_EQ(frame.height(), 480);
        ASSERT_TRUE(assertFrameNotBlank(frame));
        dumpPng("test/output/jaj2121/" + label + ".png", frame);

        int placeholderPixels = 0;
        for (Color c : frame.pixels())
            if (c.r < 60 && c.g > 180 && c.b > 180)
                placeholderPixels++;
        EXPECT_EQ(placeholderPixels, 0) << label << ": found " << placeholderPixels << " pixels "
            "matching the 'pending' missing-texture placeholder color.";
        return frame;
    };

    // ESC menu.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    captureAndCheck("live_esc_menu");

    // Options (GUIWindow_GameOptions), via pBtn_GameControls - it has a stable id
    // ("GameMenu_Controls") and moved its rect to the real MM8 slot position, so drive it by id
    // instead of a hardcoded pixel coordinate that would go stale the next time that rect moves.
    game.pressGuiButton("GameMenu_Controls");
    game.tick(3);
    captureAndCheck("live_options_screen");

    // Controls-remap (GUIWindow_GameKeyBindings) - "CONFIGURE KEYBOARD" has a stable id
    // and moved its rect to the real MM8 slot position, so drive it by id instead of the old
    // hardcoded {19,140}-{233,180} MM7-literal pixel coordinate, which this rect no longer covers.
    game.pressGuiButton("GameOptions_ConfigureKeyboard");
    game.tick(3);
    captureAndCheck("live_controls_screen");

    // Back to Options via the Controls-remap screen's own direct nav button (UIMSG_Game_OpenOptionsDialog,
    // {19,324}-{127,344}) - this screen's own internal layout is out of the scope, so this
    // hardcoded pixel coordinate (unlike the two below) is still valid. Escape would ALSO now land
    // back on Controls (fixed GameMenu.cpp's navigation bug this comment used to describe),
    // but this dedicated button is a real, separately-worth-covering path in its own right.
    game.pressAndReleaseButton(BUTTON_LEFT, 73, 334);
    game.tick(3);
    // Video-options (GUIWindow_GameVideoOptions) - same "drive by id, not a stale MM7 pixel
    // coordinate" fix as CONFIGURE KEYBOARD above.
    game.pressGuiButton("GameOptions_VideoOptions");
    game.tick(3);
    captureAndCheck("live_video_options_screen");
}

// GUIWindow_GameMenu's "options" background (see this class's own comment)
// bakes 6 blank button slots with no text - each button's real caption lived only in its own
// up-frame(GUIButton::frames.up, GUIButtonFrames.h), drawn for a single frame by
// OnButtonClick's click-flash and never on the resting (unclicked) screen. Proves all 6 captions
// are visible WITHOUT clicking anything and WITHOUT hovering (resting-frame selection) - exact
// same "resolved a real name" trap this ticket's own KB entry warns about (an archive-membership
// or "some non-blank pixels somewhere" check would have passed on the pre-fix code too; this
// positionally matches each button's own caption texture against the captured frame, same idiom
// as WorldHudChromeRendersRealAssets below).
GAME_TEST(MM8, GameMenuCaptionsRenderPersistently) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_MENU);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    struct ButtonSpec {
        const char *label;
        GUIButton *button;
    };
    for (ButtonSpec spec : {ButtonSpec{"NewGame", pBtn_NewGame}, {"SaveGame", pBtn_SaveGame},
                             {"LoadGame", pBtn_LoadGame}, {"Controls", pBtn_GameControls},
                             {"Quit", pBtn_QuitGame}, {"Resume", pBtn_Resume}}) {
        SCOPED_TRACE(spec.label);
        ASSERT_NE(spec.button, nullptr);
        ASSERT_NE(spec.button->frames.up, nullptr);
        // GUIWindow_GameMenu::Update() centers the caption within the button's rect (the caption
        // texture is smaller than the real MM8 slot) rather than drawing it at the
        // rect's raw topLeft() - mirror that exact placement here, not the button's own rect.
        // select(false, false) is the resting-frame draw, same as an unhovered Update() call.
        GraphicsImage *caption = spec.button->frames.select(false, false);
        Pointi captionPos = spec.button->rect.topLeft() +
            Pointi{(spec.button->rect.w - caption->width()) / 2, (spec.button->rect.h - caption->height()) / 2};
        double pct = spriteMatchesFramePct(frame, caption, captionPos, 0.0);
        EXPECT_GT(pct, 90.0) << spec.label << ": caption not detected on the resting (unclicked) "
            "game-menu screen (" << pct << "% positional match).";
    }
}

// Every MM8 button family registered onto the shared up/hover/down mechanism
// (GUIButtonFrames.h) resolves to real, pairwise-distinct EnglishD.lod assets - not the "pending"
// placeholder (EnglishD.lod has no such entry of its own, see GameMenuAssetsResolveRealMm8Names'
// own comment - a missing name resolves to nullptr, not a visible glyph), not the same bytes
// loaded twice under two different names. Names were confirmed via a live LodTool ls/cat + cmp
// pass against a real GOG MM8 install -
// has the raw measurements; this test
// proves the same thing from inside the engine's own loader, on every future run. Also proves the
// registry (`allMM8ButtonFamilies()`) and the live screens agree on which frames each family
// actually has (hasUp/hasHover/hasDown) - a family whose constructor stops loading a frame the
// registry still declares (or vice versa) fails here.
GAME_TEST(MM8, ButtonFrameRegistryAssetsAreRealAndDistinct) {
    REQUIRE_MM8();

    // Every registered family's live button id. The size assertion below fails loudly
    // if a family is added to the enum (GUIButtonFrames.h) without a matching row here, instead
    // of silently skipping the new family's coverage.
    struct FamilyButton {
        MM8ButtonFamily family;
        const char *buttonId;
    };
    static constexpr std::array<FamilyButton, 20> kFamilyButtons = {{
        {MM8ButtonFamily::MainMenuNew, "MainMenu_NewGame"},
        {MM8ButtonFamily::MainMenuLoad, "MainMenu_LoadGame"},
        {MM8ButtonFamily::MainMenuCredits, "MainMenu_Credits"},
        {MM8ButtonFamily::MainMenuExit, "MainMenu_ExitGame"},
        {MM8ButtonFamily::GameMenuNew, "GameMenu_NewGame"},
        {MM8ButtonFamily::GameMenuSave, "GameMenu_SaveGame"},
        {MM8ButtonFamily::GameMenuLoad, "GameMenu_LoadGame"},
        {MM8ButtonFamily::GameMenuControls, "GameMenu_Controls"},
        {MM8ButtonFamily::GameMenuQuit, "GameMenu_Quit"},
        {MM8ButtonFamily::GameMenuResume, "GameMenu_Resume"},
        // The Controls (options) screen's own families.
        {MM8ButtonFamily::GameOptionsTurnRate16x, "GameOptions_TurnRate16x"},
        {MM8ButtonFamily::GameOptionsTurnRate32x, "GameOptions_TurnRate32x"},
        {MM8ButtonFamily::GameOptionsTurnRateSmooth, "GameOptions_TurnRateSmooth"},
        {MM8ButtonFamily::GameOptionsWalkSound, "GameOptions_WalkSound"},
        {MM8ButtonFamily::GameOptionsShowHits, "GameOptions_ShowHits"},
        {MM8ButtonFamily::GameOptionsAlwaysRun, "GameOptions_AlwaysRun"},
        {MM8ButtonFamily::GameOptionsFlipOnExit, "GameOptions_FlipOnExit"},
        {MM8ButtonFamily::GameOptionsConfigureKeyboard, "GameOptions_ConfigureKeyboard"},
        {MM8ButtonFamily::GameOptionsVideoOptions, "GameOptions_VideoOptions"},
        {MM8ButtonFamily::GameOptionsReturn, "GameOptions_Return"},
    }};
    static_assert(kFamilyButtons.size() == allMM8ButtonFamilies().size(),
                  "a family was added to MM8ButtonFamily without a row in kFamilyButtons");

    auto framesDistinct = [](Ptr<GraphicsImage> a, Ptr<GraphicsImage> b) -> bool {
        const RgbaImage &ra = a->rgba();
        const RgbaImage &rb = b->rgba();
        if (ra.width() != rb.width() || ra.height() != rb.height())
            return true;
        return !std::ranges::equal(ra.pixels(), rb.pixels());
    };

    auto checkFamily = [&](MM8ButtonFamily family, const char *buttonId) {
        SCOPED_TRACE(buttonId);
        const GUIButtonFrameSpec &spec = mm8ButtonFrameSpec(family);
        GUIButton *button = findButtonById(buttonId);
        ASSERT_NE(button, nullptr);

        EXPECT_EQ(spec.hasUp, button->frames.up != nullptr) << "up frame load state doesn't match the registry.";
        EXPECT_EQ(spec.hasHover, button->frames.hover != nullptr) << "hover frame load state doesn't match the registry.";
        EXPECT_EQ(spec.hasDown, button->frames.down != nullptr) << "down frame load state doesn't match the registry.";

        if (spec.hasUp)
            EXPECT_TRUE(assets->hasEnglishDLodEntry(spec.upName)) << spec.upName << " missing from EnglishD.lod.";
        if (spec.hasHover)
            EXPECT_TRUE(assets->hasEnglishDLodEntry(spec.hoverName)) << spec.hoverName << " missing from EnglishD.lod.";
        if (spec.hasDown)
            EXPECT_TRUE(assets->hasEnglishDLodEntry(spec.downName)) << spec.downName << " missing from EnglishD.lod.";

        std::vector<std::pair<const char *, std::shared_ptr<GraphicsImage>>> loaded;
        if (button->frames.up)
            loaded.emplace_back("up", button->frames.up);
        if (button->frames.hover)
            loaded.emplace_back("hover", button->frames.hover);
        if (button->frames.down)
            loaded.emplace_back("down", button->frames.down);
        for (size_t i = 0; i < loaded.size(); i++) {
            for (size_t j = i + 1; j < loaded.size(); j++) {
                EXPECT_TRUE(framesDistinct(loaded[i].second, loaded[j].second))
                    << spec.screen << "/" << spec.button << ": " << loaded[i].first << " and "
                    << loaded[j].first << " frames are pixel-identical - not really 2 distinct assets.";
            }
        }
    };

    game.goToMainMenu();
    game.tick(2);
    for (const FamilyButton &fb : kFamilyButtons) {
        if (fb.family == MM8ButtonFamily::MainMenuNew || fb.family == MM8ButtonFamily::MainMenuLoad ||
            fb.family == MM8ButtonFamily::MainMenuCredits || fb.family == MM8ButtonFamily::MainMenuExit)
            checkFamily(fb.family, fb.buttonId);
    }

    game.startNewGame();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_MENU);
    for (const FamilyButton &fb : kFamilyButtons) {
        if (fb.family == MM8ButtonFamily::GameMenuNew || fb.family == MM8ButtonFamily::GameMenuSave ||
            fb.family == MM8ButtonFamily::GameMenuLoad || fb.family == MM8ButtonFamily::GameMenuControls ||
            fb.family == MM8ButtonFamily::GameMenuQuit || fb.family == MM8ButtonFamily::GameMenuResume)
            checkFamily(fb.family, fb.buttonId);
    }

    // The Controls (options) screen's own families - only reachable one level deeper.
    game.pressGuiButton("GameMenu_Controls");
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_OPTIONS);
    for (const FamilyButton &fb : kFamilyButtons) {
        if (fb.family != MM8ButtonFamily::MainMenuNew && fb.family != MM8ButtonFamily::MainMenuLoad &&
            fb.family != MM8ButtonFamily::MainMenuCredits && fb.family != MM8ButtonFamily::MainMenuExit &&
            fb.family != MM8ButtonFamily::GameMenuNew && fb.family != MM8ButtonFamily::GameMenuSave &&
            fb.family != MM8ButtonFamily::GameMenuLoad && fb.family != MM8ButtonFamily::GameMenuControls &&
            fb.family != MM8ButtonFamily::GameMenuQuit && fb.family != MM8ButtonFamily::GameMenuResume)
            checkFamily(fb.family, fb.buttonId);
    }
}

// The founder's own side-by-side screenshot shows the original
// glowing gold on hover where our render stayed flat - a real GraphicsImage existing in memory
// doesn't prove it's actually reaching the framebuffer. Drives the real mouse onto each
// registered family's live button (no click - moveMouse only) and asserts the rendered pixels in
// that button's own rect actually change versus a resting-mouse capture. the note that the
// click-flash (pressed) frame is too transient to screenshot from outside applies to that frame
// only - hover is a steady per-frame state, verified here on real rendered pixels, not asset
// identity (that's the previous test's job).
GAME_TEST(MM8, ButtonFrameHoverRendersDifferently) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    auto hoverDiffPct = [&](GUIButton *button) -> double {
        game.moveMouse(5, 5);  // top-left corner, away from every registered button's rect.
        game.tick(3);
        RgbaImage restFrame;
        game.runGameRoutine([&] { restFrame = render->MakeFullScreenshot(); });

        game.moveMouse(button->rect.center().x, button->rect.center().y);
        game.tick(3);
        RgbaImage hoverFrame;
        game.runGameRoutine([&] { hoverFrame = render->MakeFullScreenshot(); });

        int total = 0, differing = 0;
        for (int y = button->rect.y; y < button->rect.y + button->rect.h; y++) {
            for (int x = button->rect.x; x < button->rect.x + button->rect.w; x++) {
                if (x < 0 || x >= restFrame.width() || y < 0 || y >= restFrame.height())
                    continue;
                total++;
                if (restFrame[{x, y}] != hoverFrame[{x, y}])
                    differing++;
            }
        }
        return total > 0 ? 100.0 * differing / total : 0.0;
    };

    game.goToMainMenu();
    game.tick(2);
    for (const char *id : {"MainMenu_NewGame", "MainMenu_LoadGame", "MainMenu_Credits", "MainMenu_ExitGame"}) {
        SCOPED_TRACE(id);
        GUIButton *button = findButtonById(id);
        ASSERT_NE(button, nullptr);
        double pct = hoverDiffPct(button);
        EXPECT_GT(pct, 5.0) << id << ": hovering didn't change the rendered button region (" << pct << "% pixels differ).";
    }

    game.startNewGame();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_MENU);
    for (const char *id : {"GameMenu_NewGame", "GameMenu_SaveGame", "GameMenu_LoadGame",
                            "GameMenu_Controls", "GameMenu_Quit", "GameMenu_Resume"}) {
        SCOPED_TRACE(id);
        GUIButton *button = findButtonById(id);
        ASSERT_NE(button, nullptr);
        double pct = hoverDiffPct(button);
        EXPECT_GT(pct, 5.0) << id << ": hovering didn't change the rendered button caption (" << pct << "% pixels differ).";
    }

    // CONFIGURE KEYBOARD/VIDEO OPTIONS/RETURN on the Controls screen ship a real "_h"
    // frame too (bt_cfkbh/bt_vdoph/bt_rtrnh) - the turn-rate/toggle families on that same screen
    // don't (verified by ButtonFrameRegistryAssetsAreRealAndDistinct's own hasHover check) so
    // aren't included here.
    game.pressGuiButton("GameMenu_Controls");
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_OPTIONS);
    for (const char *id : {"GameOptions_ConfigureKeyboard", "GameOptions_VideoOptions", "GameOptions_Return"}) {
        SCOPED_TRACE(id);
        GUIButton *button = findButtonById(id);
        ASSERT_NE(button, nullptr);
        double pct = hoverDiffPct(button);
        EXPECT_GT(pct, 5.0) << id << ": hovering didn't change the rendered button caption (" << pct << "% pixels differ).";
    }
}

// Confirms the 4 non-destructive game-menu buttons actually do the right thing (drives
// the real button by id, then asserts the SCREEN_* the corresponding GameMenu.cpp handler sets -
// not just that a UIMSG_ was enqueued). New Game/Quit are covered separately below since both
// need a 2-click confirmation and end the current game session.
GAME_TEST(MM8, GameMenuButtonsOpenCorrectDialogs) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_MENU);

    auto backToMenu = [&] {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(3);
        ASSERT_EQ(current_screen_type, SCREEN_MENU);
    };

    game.pressGuiButton("GameMenu_Controls");
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_OPTIONS) << "Controls button didn't open the options dialog.";
    backToMenu();

    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_SAVEGAME) << "Save Game button didn't open the save dialog.";
    backToMenu();

    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_LOADGAME) << "Load Game button didn't open the load dialog.";
    backToMenu();

    game.pressGuiButton("GameMenu_Resume");
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_GAME) << "Resume button didn't return to the game.";
}

// Quit needs 2 clicks (Game_QuitGameWhilePlaying, GameMenu.cpp, arms a confirmation on
// the first click and only actually quits on the second) - proven explicitly here rather than
// just relying on the fact that EngineController::goToMainMenu() already exercises this same path
// indirectly on every other test's teardown.
GAME_TEST(MM8, GameMenuQuitButtonReturnsToMainMenu) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_MENU);

    game.pressGuiButton("GameMenu_Quit");
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_MENU) << "first Quit click should only arm the confirmation prompt.";
    EXPECT_NE(GetCurrentMenuID(), MENU_MAIN);

    game.pressGuiButton("GameMenu_Quit");
    for (int i = 0; i < 60 && GetCurrentMenuID() != MENU_MAIN; i++)
        game.tick(1);
    EXPECT_EQ(GetCurrentMenuID(), MENU_MAIN) << "second Quit click didn't return to the main menu.";
}

// New Game needs the same 2-click confirmation as Quit (Game_StartNewGameWhilePlaying,
// GameMenu.cpp) and, on confirm, re-enters party creation exactly like a fresh
// EngineController::startNewGame() does from the main menu - same PartyCreation_OK +
// skipLoadingScreen() recipe, just reached via a different button.
GAME_TEST(MM8, GameMenuNewGameButtonStartsFreshGame) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_MENU);

    game.pressGuiButton("GameMenu_NewGame");
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_MENU) << "first New Game click should only arm the confirmation prompt.";

    game.pressGuiButton("GameMenu_NewGame");
    game.tick(2);
    game.pressGuiButton("PartyCreation_OK");
    game.skipLoadingScreen();
    game.tick(5);

    EXPECT_EQ(current_screen_type, SCREEN_GAME) << "New Game button didn't restart into a fresh game.";
    ASSERT_TRUE(pParty->hasActiveCharacter());
}

// Drives a real click at the DRAWN CENTRE of every Controls-screen widget (this
// ticket's own DoD rule 8 requirement) and asserts the corresponding
// `engine->config->settings` value actually changed, or the expected sub-screen actually opened/
// returned to Controls - not the ESC menu (see this ticket's own GameMenu.cpp navigation fix). A
// pixel/asset check alone wouldn't catch point 2's root cause: every hitbox sat at a stale MM7
// coordinate that happened to never overlap anything a "does it render" test would click.
GAME_TEST(MM8, GameOptionsWidgetsClickThroughCorrectly) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    game.pressGuiButton("GameMenu_Controls");
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_OPTIONS);

    // Turn rate: 3 mutually-exclusive buttons at their real MM8 slot (point 2 - MM7's stale
    // {22,270}/{93,270}/{164,270} literals never lined up with these).
    game.pressGuiButton("GameOptions_TurnRate16x");
    game.tick(2);
    EXPECT_EQ(engine->config->settings.TurnSpeed.value(), 128) << "16x didn't set TurnSpeed.";
    game.pressGuiButton("GameOptions_TurnRate32x");
    game.tick(2);
    EXPECT_EQ(engine->config->settings.TurnSpeed.value(), 64) << "32x didn't set TurnSpeed.";
    game.pressGuiButton("GameOptions_TurnRateSmooth");
    game.tick(2);
    EXPECT_EQ(engine->config->settings.TurnSpeed.value(), 0) << "SMOOTH didn't set TurnSpeed.";

    // 4 toggles - each flips its own setting only.
    bool before = engine->config->settings.WalkSound.value();
    game.pressGuiButton("GameOptions_WalkSound");
    game.tick(2);
    EXPECT_EQ(engine->config->settings.WalkSound.value(), !before) << "WALKSOUND didn't toggle.";

    before = engine->config->settings.ShowHits.value();
    game.pressGuiButton("GameOptions_ShowHits");
    game.tick(2);
    EXPECT_EQ(engine->config->settings.ShowHits.value(), !before) << "SHOW HITS didn't toggle.";

    before = engine->config->settings.AlwaysRun.value();
    game.pressGuiButton("GameOptions_AlwaysRun");
    game.tick(2);
    EXPECT_EQ(engine->config->settings.AlwaysRun.value(), !before) << "ALWAYS RUN didn't toggle.";

    before = engine->config->settings.FlipOnExit.value();
    game.pressGuiButton("GameOptions_FlipOnExit");
    game.tick(2);
    EXPECT_EQ(engine->config->settings.FlipOnExit.value(), !before) << "FLIP ON EXIT didn't toggle.";

    // 3 volume sliders - left arrow / right arrow / a click on the track itself, each row driven
    // by its own real MM8 button id (point 2's slider-arrow/track literals were also MM7's).
    auto checkSlider = [&](const char *prefix, ConfigEntry<int> &level) {
        SCOPED_TRACE(prefix);
        int start = level.value();
        game.pressGuiButton(fmt::format("GameOptions_{}ArrowLeft", prefix));
        game.tick(2);
        EXPECT_EQ(level.value(), std::max(0, start - 1)) << "left arrow didn't decrement.";

        int afterLeft = level.value();
        game.pressGuiButton(fmt::format("GameOptions_{}ArrowRight", prefix));
        game.tick(2);
        EXPECT_EQ(level.value(), std::min(9, afterLeft + 1)) << "right arrow didn't increment.";

        game.pressGuiButton(fmt::format("GameOptions_{}Track", prefix));
        game.tick(2);
        // The track button's own rect center (measured kMm8VolumeTrackX/Width) always
        // resolves to level 5 - GUIButton::Contains()/pressGuiButton() click its exact center.
        EXPECT_EQ(level.value(), 5) << "clicking the track's centre didn't set the expected level.";
    };
    checkSlider("SoundVolume", engine->config->settings.SoundLevel);
    checkSlider("MusicVolume", engine->config->settings.MusicLevel);
    checkSlider("VoiceVolume", engine->config->settings.VoiceLevel);

    // CONFIGURE KEYBOARD / VIDEO OPTIONS - both open their sub-screen, and Escape from either one
    // lands back on Controls (point 6's navigation fix, GameMenu.cpp), not the ESC menu.
    game.pressGuiButton("GameOptions_ConfigureKeyboard");
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_KEYBOARD_OPTIONS) << "CONFIGURE KEYBOARD didn't open the key-bindings screen.";
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_OPTIONS) << "Escape from Key Bindings should land back on Controls, not the ESC menu.";

    game.pressGuiButton("GameOptions_VideoOptions");
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_VIDEO_OPTIONS) << "VIDEO OPTIONS didn't open the video-options screen.";
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_OPTIONS) << "Escape from Video Options should land back on Controls, not the ESC menu.";

    // RETURN goes back a level, to the ESC menu (unaffected by the navigation fix above - this
    // path was already correct).
    game.pressGuiButton("GameOptions_Return");
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_MENU) << "RETURN didn't go back to the ESC menu.";
}

// World-view HUD chrome the founder found missing vs the original - compass cartouche
// and portrait HP/SP bar for the skull-panel/
// top-left-figure "no MM8 asset found" verdicts, which have nothing to render and so nothing this
// test can check). Real-GL capture proves BOTH that the newly-loaded assets ("ib-comp-a"/
// "compcovr"/"manafrm"/"manag"/"manab") actually resolve AND that they're composited at the
// measured screen position - not just "some non-blank pixels somewhere", which wouldn't catch a
// regression that silently stopped calling GameUI_DrawCompass() or reverted the bar's frame/fill
// position while still touching the framebuffer elsewhere.
GAME_TEST(MM8, WorldHudChromeRendersRealAssets) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);

    // A fresh new-game party is at full HP, so the HP bar should be filled to its own full texture
    // height (49px) - pin that precondition rather than silently tolerating whatever it happens to
    // be, since a partial fill would make the region-match check below meaningless. Mana isn't
    // pinned the same way: the default new-game class can have zero max mana (e.g. a martial
    // class), in which case GameUI_DrawLifeManaBars() correctly skips the SP fill draw entirely -
    // the SP check below only runs when this character actually has a mana pool.
    Character &activeCharacter = pParty->activeCharacter();
    ASSERT_EQ(activeCharacter.health, activeCharacter.GetMaxHealth());
    ASSERT_EQ(activeCharacter.mana, activeCharacter.GetMaxMana());

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2226", ec);
    Blob png = png::encode(frame);
    std::ofstream f("test/output/jaj2226/live_world_hud.png", std::ios::binary);
    f.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
    f.close();

    // No "pending" missing-texture placeholder pixels anywhere - same signature/threshold as
    // LoadGameScreenUsesMm8Assets/SaveGameScreenUsesMm8Assets above.
    int placeholderPixels = 0;
    for (Color c : frame.pixels())
        if (c.r < 60 && c.g > 180 && c.b > 180)
            placeholderPixels++;
    EXPECT_EQ(placeholderPixels, 0) << "Found " << placeholderPixels << " pixels matching the "
        "'pending' missing-texture placeholder color in the world-view HUD frame.";

    constexpr double kThreshold = 50.0; // default anti-aliasing and gamma-ignore band of the pixel diff.

    // 1)/2) Compass cover frame ("compcovr") and direction-letter strip ("ib-comp-a"):
    // root-caused and fixed the real bug: GameUI_DrawCompass() used to be called from DrawGUI(),
    // BEFORE GUI_UpdateWindows() drew the opaque 640x29 "topbar" background over the same screen
    // position every tick. Now gated for real (was informational-only while unfixed).
    std::shared_ptr<GraphicsImage> compassFrame = assets->getImage_ColorKeyFromIconsUILOD("compcovr");
    ASSERT_NE(compassFrame, nullptr);
    double compassFramePct = spriteMatchesFramePct(frame, compassFrame, {295, 4}, kThreshold);
    EXPECT_GT(compassFramePct, 90.0) << "Compass cover frame ('compcovr') opaque pixels only " << compassFramePct
        << "% match the frame at (295,4).";

    std::shared_ptr<GraphicsImage> compassStrip = assets->getImage_ColorKey("ib-comp-a");
    ASSERT_NE(compassStrip, nullptr);
    int stripDrawX = static_cast<int>(floorf((pParty->_viewYaw * 0.1171875) + 0.5f) + 50);
    const RgbaImage &stripImg = compassStrip->rgba();
    int stripMatched = 0, stripTotal = 0;
    for (int y = 0; y < 9; y++) {
        for (int x = 306; x < 332; x++) {
            // The strip texture is only 9px tall (its own local y range, drawn starting at screen
            // y=10) - the frame-side lookup below offsets by +10 into screen space, but indexing
            // the texture itself must stay in its own 0-8 range, not also add the screen offset.
            int localX = x - stripDrawX, localY = y;
            if (localX < 0 || localX >= stripImg.width() || localY < 0 || localY >= stripImg.height())
                continue;
            Color c = stripImg[{localX, localY}];
            if (c.a == 0)
                continue;
            stripTotal++;
            Color a = frame[{x, y + 10}];
            double dr = static_cast<double>(a.r) - c.r, dg = static_cast<double>(a.g) - c.g, db = static_cast<double>(a.b) - c.b;
            if (std::sqrt(dr * dr + dg * dg + db * db) <= kThreshold)
                stripMatched++;
        }
    }
    double stripPct = stripTotal > 0 ? 100.0 * stripMatched / stripTotal : 0.0;
    EXPECT_GT(stripPct, 90.0) << "Compass direction-letter strip ('ib-comp-a') opaque pixels only "
        << stripPct << "% match (" << stripMatched << "/" << stripTotal << ").";

    // 3) HP/SP bar enclosing frame ("manafrm", icons.lod) at its measured position (82,428).
    std::shared_ptr<GraphicsImage> barFrame = assets->getImage_ColorKey("manafrm");
    ASSERT_NE(barFrame, nullptr);
    double barFramePct = spriteMatchesFramePct(frame, barFrame, {82, 428}, kThreshold);
    EXPECT_GT(barFramePct, 90.0) << "HP/SP bar frame ('manafrm') opaque pixels only " << barFramePct
        << "% match the frame at (82,428).";

    // 4) HP fill column ("manag", full green since the party is at full health) at (83,430) -
    // "manafrm" has full-height 1px opaque bars at local x=0/4/8 (left border/center divider/right
    // border, measured pixel-by-pixel from the decoded texture) with transparent gaps either side,
    // so the 3px-wide HP fill belongs at local x=1-3 (screen 83-85), left of the divider.
    std::shared_ptr<GraphicsImage> hpFill = assets->getImage_ColorKey("manag");
    ASSERT_NE(hpFill, nullptr);
    double hpFillPct = spriteMatchesFramePct(frame, hpFill, {83, 430}, kThreshold);
    EXPECT_GT(hpFillPct, 90.0) << "HP fill column ('manag') opaque pixels only " << hpFillPct
        << "% match the frame at (83,430) - full-health fill doesn't look like it's actually drawn.";

    // 5) SP fill column ("manab") at (87,430), local x=5-7 (right of the divider, left of the right
    // border) - full blue only when this character actually has a mana pool (the default new-game
    // class can be a martial class with GetMaxMana()==0, in which case GameUI_DrawLifeManaBars()
    // correctly skips the draw and there's nothing to check here).
    if (activeCharacter.GetMaxMana() > 0) {
        std::shared_ptr<GraphicsImage> spFill = assets->getImage_ColorKey("manab");
        ASSERT_NE(spFill, nullptr);
        double spFillPct = spriteMatchesFramePct(frame, spFill, {87, 430}, kThreshold);
        EXPECT_GT(spFillPct, 90.0) << "SP fill column ('manab') opaque pixels only " << spFillPct
            << "% match the frame at (87,430) - full-mana fill doesn't look like it's actually drawn.";
    }
}

// The world HUD's Game_CastSpell/Game_Rest/
// Game_QuickReference/Game_GameSettings command-icon buttons had NO real MM8 art at all -
// `LodTool ls` across icons.lod/icons.UI.lod/"00 add.icons.lod"/"00 patch.icons.lod"/EnglishD.lod
// found zero matches for the MM7 "ib-m1d"/"ib-m2d"/"ib-m3d"/"ib-m4d" family (contra the own
// census, which had wrongly assumed these already resolved). Real MM8 art is
// "butn1u".."butn4u" (icons.lod, alignment-invariant, unclaimed by any other code path) -
// identified by shape (bedroll/hood/magnifying-glass/key) and pinned via SSD sprite-correlation
// against project data's real top-bar icon row. That correlation also explains why
// only the one-frame OnButtonClick flash (this ticket's named symptom) was ever reported broken:
// the buttons' MM7-inherited y=450 position sits entirely behind the minimap panel, so the
// persistent icon was invisible either way - only the flash (drawn by a freshly-pushed GUIWindow,
// on top of the minimap) ever surfaced the "pending" placeholder glyph. Fixed both defects
// together: real asset names AND the real MM8 top-bar position (both gated on gameType(), MM7
// untouched).
GAME_TEST(MM8, WorldHudCommandIconsResolveRealMm8Assets) {
    REQUIRE_MM8();

    // Real archive membership - this would have failed loud pre-fix ("ib-m1d-a" etc don't exist
    // in any MM8 LOD, so the buttons silently fell back to the "pending" placeholder texture).
    EXPECT_TRUE(assets->hasIconsLodEntry("butn1u"));
    EXPECT_TRUE(assets->hasIconsLodEntry("butn2u"));
    EXPECT_TRUE(assets->hasIconsLodEntry("butn3u"));
    EXPECT_TRUE(assets->hasIconsLodEntry("butn4u"));

    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);

    // The row: {380,2} is the scroll ("butn1u") opening the map book
    // (pBtn_MapBook), {425,2} is the tent ("butn2u") opening rest - there IS no cast-spell button
    // in MM8's row (the spellbook opens from the pBtn_Skull bookend). This test now asserts THAT
    // mapping; the sprite<->action pairing it asserts is proven functionally by
    // TopBarButtonScrollOpensMapBook / TopBarButtonTentOpensRest above.
    ASSERT_NE(pBtn_MapBook, nullptr);
    ASSERT_NE(pBtn_Rest, nullptr);
    ASSERT_NE(pBtn_QuickReference, nullptr);
    ASSERT_NE(pBtn_GameSettings, nullptr);
    EXPECT_EQ(pBtn_CastSpell, nullptr);

    // Structural proof the one-frame click-flash (OnButtonClick::Update draws vTextures[0], the
    // SAME texture as the persistent icon) will draw REAL MM8 art, not the "pending" placeholder
    // fallback (which decodes at 53x52 - the placeholder-refs/pending-glyph.png - none of
    // these real sizes match that, so a regression back to the old names would fail this loudly).
    ASSERT_FALSE(pBtn_MapBook->vTextures.empty());
    ASSERT_FALSE(pBtn_Rest->vTextures.empty());
    ASSERT_FALSE(pBtn_QuickReference->vTextures.empty());
    ASSERT_FALSE(pBtn_GameSettings->vTextures.empty());
    EXPECT_EQ(pBtn_MapBook->vTextures[0]->size(), Sizei(40, 24));
    EXPECT_EQ(pBtn_Rest->vTextures[0]->size(), Sizei(40, 24));
    EXPECT_EQ(pBtn_QuickReference->vTextures[0]->size(), Sizei(60, 24));
    EXPECT_EQ(pBtn_GameSettings->vTextures[0]->size(), Sizei(50, 24));

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    constexpr double kThreshold = 50.0; // default anti-aliasing and gamma-ignore band of the pixel diff.

    struct IconCheck {
        const char *label;
        GUIButton *button;
    };
    for (const IconCheck &check : {
        IconCheck{"Map Book / scroll ('butn1u')", pBtn_MapBook},
        IconCheck{"Rest / tent ('butn2u')", pBtn_Rest},
        IconCheck{"Quick Reference ('butn3u')", pBtn_QuickReference},
        IconCheck{"Game Settings ('butn4u')", pBtn_GameSettings},
    }) {
        double pct = spriteMatchesFramePct(frame, check.button->vTextures[0], check.button->rect.topLeft(), kThreshold);
        EXPECT_GT(pct, 90.0) << check.label << " command icon opaque pixels only " << pct
            << "% match the frame at its own button rect (" << check.button->rect.x << ","
            << check.button->rect.y << ") - not actually rendered there.";
    }
}

// The minimap zoom +/- buttons were never drawn at all outside their one-frame
// OnButtonClick flash (same missing-persistent-draw class as WorldHudCommandIconsResolveRealMm8Assets
// above), and still used MM7's "ib-autout-*"/"ib-autin-*" asset/position - real MM8 art is
// alignment-invariant "map+up"/"map-up" (icons.lod) at/(624,460), both measured via SSD
// sprite correlation against project data and project data
// building-step1.png (both agree exactly).
GAME_TEST(MM8, MinimapZoomButtonsRenderAndFunction) {
    REQUIRE_MM8();

    EXPECT_TRUE(assets->hasIconsLodEntry("map+up"));
    EXPECT_TRUE(assets->hasIconsLodEntry("map-up"));

    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);

    ASSERT_NE(pBtn_ZoomIn, nullptr);
    ASSERT_NE(pBtn_ZoomOut, nullptr);
    ASSERT_FALSE(pBtn_ZoomIn->vTextures.empty());
    ASSERT_FALSE(pBtn_ZoomOut->vTextures.empty());
    EXPECT_EQ(pBtn_ZoomIn->vTextures[0]->size(), Sizei(13, 15));
    EXPECT_EQ(pBtn_ZoomOut->vTextures[0]->size(), Sizei(13, 15));
    EXPECT_EQ(pBtn_ZoomIn->rect.topLeft(), Pointi(624, 373));
    EXPECT_EQ(pBtn_ZoomOut->rect.topLeft(), Pointi(624, 460));

    // 1) Persistent per-frame draw proof - same idiom/threshold as
    // WorldHudCommandIconsResolveRealMm8Assets above.
    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    constexpr double kThreshold = 50.0; // default anti-aliasing and gamma-ignore band of the pixel diff.

    struct ButtonCheck {
        const char *label;
        GUIButton *button;
    };
    for (const ButtonCheck &check : {
        ButtonCheck{"Zoom In ('map+up')", pBtn_ZoomIn},
        ButtonCheck{"Zoom Out ('map-up')", pBtn_ZoomOut},
    }) {
        double pct = spriteMatchesFramePct(frame, check.button->vTextures[0], check.button->rect.topLeft(), kThreshold);
        EXPECT_GT(pct, 90.0) << check.label << " opaque pixels only " << pct
            << "% match the frame at its own button rect (" << check.button->rect.x << ","
            << check.button->rect.y << ") - not actually rendered there.";
    }

    // 2) Functional proof - a real synthetic click actually changes the minimap zoom level, not
    // just flashes. Default new-game party spawns outdoors (Dagger Wound Island), so
    // uMinimapZoom starts at 512 (Viewport.cpp) - well clear of either clamp (outdoor: 512-2048),
    // so one zoom-in-then-zoom-out round trip returns to the exact starting value.
    unsigned zoomBefore = viewparams->uMinimapZoom;
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_ZoomIn->rect.center().x, pBtn_ZoomIn->rect.center().y);
    game.tick(3);
    unsigned zoomAfterIn = viewparams->uMinimapZoom;
    EXPECT_GT(zoomAfterIn, zoomBefore) << "Clicking the zoom-in button didn't increase uMinimapZoom "
        "(was " << zoomBefore << ", still " << zoomAfterIn << ").";

    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_ZoomOut->rect.center().x, pBtn_ZoomOut->rect.center().y);
    game.tick(3);
    unsigned zoomAfterOut = viewparams->uMinimapZoom;
    EXPECT_EQ(zoomAfterOut, zoomBefore) << "Clicking the zoom-out button after zoom-in didn't return "
        "uMinimapZoom to its original value (before=" << zoomBefore << ", afterIn=" << zoomAfterIn <<
        ", afterOut=" << zoomAfterOut << ").";
}

// The exploration HUD's remaining 3 missing elements the founder found vs the original -
// top-bar left figurine ("asil00"), top-bar right skull ("asir00", a real GUIButton opening the
// spellbook), and the portrait-frame HP-tier status gem ("statg"/"staty"/"statr", previously
// loaded but never drawn). See for
// how each was identified (live click-testing against the original, not guessed from icons.lod
// names) and project data + project data
// for why both bookends are gated to SCREEN_GAME only (neither appears once the original enters
// dialogue or a shop/house screen).
GAME_TEST(MM8, WorldHudBookendIconsAndStatusGemRenderRealMm8Assets) {
    REQUIRE_MM8();

    // Real archive membership - would have failed loud pre-fix.
    EXPECT_TRUE(assets->hasIconsLodEntry("asil00"));
    EXPECT_TRUE(assets->hasIconsLodEntry("asir00"));
    EXPECT_TRUE(assets->hasIconsLodEntry("statg"));

    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);

    ASSERT_EQ(current_screen_type, SCREEN_GAME);
    ASSERT_NE(pBtn_Skull, nullptr);
    ASSERT_FALSE(pBtn_Skull->vTextures.empty());
    EXPECT_EQ(pBtn_Skull->rect.topLeft(), Pointi(576, 0));
    EXPECT_EQ(pBtn_Skull->vTextures[0]->size(), Sizei(64, 64));

    // A fresh new-game party is at full HP, so the status gem should render its green tier - pin
    // the precondition rather than tolerating whatever it happens to be (same idiom as
    // WorldHudChromeRendersRealAssets's HP-bar-fill pin above).
    Character &activeCharacter = pParty->activeCharacter();
    ASSERT_EQ(activeCharacter.health, activeCharacter.GetMaxHealth());

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    constexpr double kThreshold = 50.0; // default anti-aliasing and gamma-ignore band of the pixel diff.

    // 1) Top-bar left figurine ("asil00") at (0,0).
    std::shared_ptr<GraphicsImage> figurine = assets->getImage_Solid("asil00");
    ASSERT_NE(figurine, nullptr);
    double figurinePct = spriteMatchesFramePct(frame, figurine, {0, 0}, kThreshold);
    EXPECT_GT(figurinePct, 90.0) << "Top-bar figurine ('asil00') opaque pixels only " << figurinePct
        << "% match the frame at (0,0).";

    // 2) Top-bar right skull ("asir00") - drawn via pBtn_Skull's own vTextures[0]/rect, real
    // GUIButton same as the other 4 command icons.
    ASSERT_NE(pBtn_Skull->vTextures[0], nullptr);
    double skullPct = spriteMatchesFramePct(frame, pBtn_Skull->vTextures[0], pBtn_Skull->rect.topLeft(), kThreshold);
    EXPECT_GT(skullPct, 90.0) << "Top-bar skull ('asir00') opaque pixels only " << skullPct
        << "% match the frame at its own button rect.";

    // 3) Portrait-frame status gem, green tier ("statg") at (11,456).
    std::shared_ptr<GraphicsImage> gem = assets->getImage_ColorKey("statg");
    ASSERT_NE(gem, nullptr);
    double gemPct = spriteMatchesFramePct(frame, gem, {11, 456}, kThreshold);
    EXPECT_GT(gemPct, 90.0) << "Status gem ('statg') opaque pixels only " << gemPct
        << "% match the frame at (11,456) - full-health gem doesn't look like it's actually drawn.";
}

// Arcomage's sprites.pcx/layout.pcx were unconditionally requested from icons.lod, which
// only ships MM7's copies - MM8 relocated them into EnglishD.lod (same title.pcx/
// lsave640 pattern). EnglishD.lod has no "pending" placeholder entry of its own (confirmed via
// `LodTool ls`, same finding as GameMenuAssetsResolveRealMm8Names above), so `hasEnglishDLodEntry`
// (a direct archive-membership check, same one the loaders use) is the right existence proof here.
GAME_TEST(MM8, ArcomageAssetsResolveRealMm8Names) {
    REQUIRE_MM8();

    EXPECT_TRUE(assets->hasEnglishDLodEntry("sprites.pcx")) << "sprites.pcx missing from this MM8 install's EnglishD.lod.";
    EXPECT_TRUE(assets->hasEnglishDLodEntry("layout.pcx")) << "layout.pcx missing from this MM8 install's EnglishD.lod.";

    std::shared_ptr<GraphicsImage> sprites = assets->getImage_PCXFromEnglishDLOD("sprites.pcx", colorTable.Blue);
    ASSERT_NE(sprites, nullptr);
    EXPECT_GT(sprites->width(), 0);
    EXPECT_GT(sprites->height(), 0);

    std::shared_ptr<GraphicsImage> background = assets->getImage_PCXFromEnglishDLOD("layout.pcx");
    ASSERT_NE(background, nullptr);
    EXPECT_GT(background->width(), 0);
    EXPECT_GT(background->height(), 0);
}

GAME_TEST(MM8, CreditsScreenSkipsUnportedAssetsForMm8) {
    REQUIRE_MM8();

    // Credits screen background asset (mm6title.pcx) has no MM8 equivalent.
    // Verify that gating the load on gameType() doesn't crash the screen.
    // Navigate the proper game flow: main menu -> click Credits -> verify screen renders/closes cleanly.

    game.goToMainMenu();
    game.pressGuiButton("MainMenu_Credits");
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_CREATORS) << "Credits screen should open.";

    // Tick several frames to exercise the Update() method, which renders the background texture.
    // This exercises the skip-draw gating in UICredits.cpp (line 45-46 checks _mm6TitleTexture before drawing).
    game.tick(10);

    // Close the Credits screen via ESC (UIMSG_Escape).
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);

    // Verify no crashes occurred during screen open/update/close.
    // If UICredits.cpp's skip-draw gating had issues (nullptr dereference), we would have crashed by now.
}

// Replaces the MM8.RestScreenSkipsUnportedAssetsForMm8, whose premise ("restmain,
// restb1-4, restexit have no MM8 equivalents") this ticket disproved - the whole screen ships in
// EnglishD.lod under rest-derived names (census recorded in GUIWindow_Rest's ctor). This test pins
// the port: every asset resolves, every button carries its click-flash texture and its measured
// retail rect, and the screen still constructs/ticks clean.
GAME_TEST(MM8, RestScreenUsesPortedAssets) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);

    // Directly construct GUIWindow_Rest - avoids the unrelated UIMSG_RestWindow gates (proximity,
    // turn-based mode, airborne/water flags); functional coverage is RestScreenOptionsWork below.
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Rest>();

    ASSERT_NE(rest_ui_restmain, nullptr) << "restmain did not load from EnglishD.lod - black-screen regression.";
    ASSERT_NE(rest_ui_mm8_plate_4, nullptr) << "r8hu (Rest & Heal plate) did not load from EnglishD.lod.";
    ASSERT_NE(rest_ui_mm8_plate_1, nullptr) << "rdawnu (Wait Until Dawn plate) did not load from EnglishD.lod.";
    ASSERT_NE(rest_ui_mm8_plate_2, nullptr) << "r1hu (Wait One Hour plate) did not load from EnglishD.lod.";
    ASSERT_NE(rest_ui_mm8_plate_3, nullptr) << "r5mu (Wait 5 Minutes plate) did not load from EnglishD.lod.";
    ASSERT_NE(rest_ui_mm8_plate_exit, nullptr) << "rexitu (Exit Rest plate) did not load from EnglishD.lod.";
    EXPECT_NE(rest_ui_sky_frame_current, nullptr)
        << "TERRA sky frame did not load under MM8 - OutdoorLocation::LoadActualSkyFrame's 4-digit "
           "census lookup regressed.";

    // Measured retail geometry (founder capture, scale-exact 2x) - guards against silent reversion
    // to the inherited MM7 rects, which miss MM8's plates entirely. Stored rect is w+1/h+1
    // (CreateButton's closed-interval convention).
    EXPECT_EQ(pButton_RestUI_Main->rect, Recti(60, 156, 273, 43));
    EXPECT_EQ(pButton_RestUI_WaitUntilDawn->rect, Recti(99, 240, 189, 31));
    EXPECT_EQ(pButton_RestUI_Wait1Hour->rect, Recti(99, 272, 189, 31));
    EXPECT_EQ(pButton_RestUI_Wait5Minutes->rect, Recti(99, 304, 189, 31));
    EXPECT_EQ(pButton_RestUI_Exit->rect, Recti(362, 300, 186, 44));

    for (GUIButton *button : {pButton_RestUI_Main, pButton_RestUI_WaitUntilDawn, pButton_RestUI_Wait1Hour,
                              pButton_RestUI_Wait5Minutes, pButton_RestUI_Exit}) {
        ASSERT_NE(button, nullptr);
        EXPECT_FALSE(button->vTextures.empty()) << "rest button lost its click-flash texture";
    }

    // Tick Update() through the render thread - exercises the persistent plate draws and the
    // clock/food text slots with real art behind them.
    game.tick(2);

    pGUIWindow_CurrentMenu = nullptr;
    game.tick(1);
}

GAME_TEST(MM8, ConfirmationDialogueSkipsUnportedAssetsForMm8) {
    REQUIRE_MM8();

    // The MM7 confirmation-dialogue chrome (BUTTESC2/BUTTYES2 click-flash backgrounds,
    // x_x_u/x_ok_u per-frame icon overlays) has no MM8 equivalent in any LOD and is now gated
    // MM7-only in UI_Create() (GUIWindow.cpp). Verify the four globals stay null under MM8 (the
    // skip-draw took effect) and that a real confirmation dialogue - GUIWindow_Travel, the
    // simplest GUIWindow_Transition subclass, same draw calls as the door-entry/exit and
    // house-transition variants (UITransition.cpp/UIHouses.cpp) - constructs and updates without
    // crashing now that those pointers are null (DrawQuad2D/GUIButton::vTextures are null-safe).
    // Update() must run through game.tick() (which marshals onto the render thread), not be
    // called directly - GUIWindow_Travel's constructor registers itself into `lWindowList`
    // (GUIWindow's base ctor), and GUIWindow::Update() iterates `lWindowList` and calls each
    // window's own Update() there already, same as the Rest screen test below.
    ASSERT_EQ(dialogue_ui_x_x_u, nullptr) << "x_x_u should be skip-drawn (no MM8 asset) for MM8.";
    ASSERT_EQ(ui_buttdesc2, nullptr) << "BUTTESC2 should be skip-drawn (no MM8 asset) for MM8.";
    ASSERT_EQ(dialogue_ui_x_ok_u, nullptr) << "x_ok_u should be skip-drawn (no MM8 asset) for MM8.";
    ASSERT_EQ(ui_buttyes2, nullptr) << "BUTTYES2 should be skip-drawn (no MM8 asset) for MM8.";

    game.startNewGame();
    game.tick(10);

    auto travelWindow = std::make_unique<GUIWindow_Travel>();
    game.tick(2);
    travelWindow = nullptr;
    game.tick(1);

    // Verify no crashes occurred during construction, update, or destruction.
}

// GUIWindow_CharacterRecord's Stats/Skills/Inventory/Awards/Exit tab-button row had NO
// persistent per-frame draw at all before that fix (only a momentary click-flash animation and
// the already-known, MM8-skip-drawn active-tab highlight existed).
//
// This test originally counted pixels near `colorTable.StarkWhite`, the fill
// colour of a code-drawn `DrawLabel` caption that stood in for missing MM8 button art
// that was not available then. Real MM8 art ("but2Xu/d/h", EnglishD.lod) now backs this row instead
// (UICharacter.cpp's constructor) and bakes its own caption in whatever colour the original
// artist used - not `StarkWhite` - so that detector would false-negative on the real fix. Proves
// the real thing directly instead: each button's own decoded texture must appear at its own
// production position, pixel-for-pixel (same positional-match idiom `HudHiddenOnFullScreenWindows`
// uses for the minimap frame) - Inventory (the tab this test opens) checks its "h" (active)
// state, the other 4 check their resting "u" state.
// The founder's "картинка слишком длинная" report root-caused NOT to `kMm8CharacterRecordDollBox`
// itself (re-verified pixel-identical to canon, still {467,22,173,345}) but to `DrawMm8Doll`'s
// backdrop layer never being clipped to its own box (`SetUIClipRect(box)` used to be set only
// right before the body draw, AFTER the backdrop) - the unscaled 378px-tall `backdoll` art
// overflowed the box's 345px-tall bottom edge by ~29px, painting its own floor/reflection/shadow
// art straight through the marble band underneath the tab row. Proves the fix directly: the flat
// marble panel fill that belongs in that band (`FillRect(8,346,467,20)`'s own colour, sampled off
// this exact screen - see the comment on that call) is consistently green-tinted (green
// channel exceeds red/blue by ~13 on average, measured across a live capture); `backdoll`'s own
// overflowing floor/shadow content is NOT (near-black or neutral gray, green bias ~-1 on average,
// measured the same way with the pre-fix clip order reproduced via a throwaway local revert) -
// a channel-ratio signature, not an absolute-brightness one, since the overflow content varies
// with which body/shadow pixels happen to fall in the overflow band on a given portrait. RED
// control (logged in this ticket's Linear comment): temporarily moving `DrawMm8Doll`'s
// `SetUIClipRect(box)` back to right before the body draw (its pre-fix position, after the
// backdrop) reproduces the overflow and drops the average green bias from ~13 to ~-1, failing
// this test.
GAME_TEST(MM8, CharacterRecordDollBoxDoesNotOverflowPastTabRow) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2559", ec);
    Blob framePng = png::encode(frame);
    std::ofstream out("test/output/jaj2559/doll-box-overflow-check.png", std::ios::binary);
    out.write(reinterpret_cast<const char *>(framePng.data()), static_cast<std::streamsize>(framePng.size()));

    // The tab row itself occupies y=[340,366]; this checks the marble band right below the box's
    // own real bottom edge (kDollBox.y + kDollBox.h == 367) across the doll box's column range
    // only (tab buttons never reach x=467+).
    long greenBiasSum = 0;
    int sampleCount = 0;
    for (int x = kDollBox.x + 3; x < kDollBox.x + kDollBox.w; x += 2) {
        for (int y = kDollBox.y + kDollBox.h + 1; y < kDollBox.y + kDollBox.h + 28; y++) {
            Color c = frame[{x, y}];
            greenBiasSum += c.g - std::max(c.r, c.b);
            sampleCount++;
        }
    }
    double avgGreenBias = static_cast<double>(greenBiasSum) / sampleCount;
    EXPECT_GT(avgGreenBias, 6.0)
        << "The marble band below the tab row (y=[" << (kDollBox.y + kDollBox.h + 1) << ","
        << (kDollBox.y + kDollBox.h + 28) << "]) has lost its characteristic green tint (avg "
           "green-channel bias " << avgGreenBias << ", expected >6 - a real marble sample averages "
           "~13, an overflowing doll-panel-content sample averages ~-1) - doll panel content is "
           "likely bleeding past the box's own bottom edge (y=367). See "
           "test/output/jaj2559/doll-box-overflow-check.png.";
}

// MM7's magnifying-glass icon (`MAGNIF-B`) was drawn only in the MM7-only
// `CharacterUI_DrawPaperdoll` path - never reached for MM8, which always takes the `DrawMm8Doll`
// branch - even though the same asset genuinely exists in MM8's own icons.lod (full census: only
// icons.lod has it, among icons.UI.lod/EnglishD.lod/EnglishT.lod/bitmaps.lod/sprites.lod/
// games.lod/new.lod) and a brute-force offset search against `project data
// haleyther-record.png` found a near-pixel-identical fit at the SAME position MM7's code already
// uses - see `kMm8CharacterRecordMagnifierBox`'s comment. This proves the button is not
// just registered but actually FUNCTIONAL: clicking it toggles `bRingsShownInCharScreen` AND
// visibly changes the rendered doll-panel frame (the `BACKHAND` slot-frame overlay, also
// confirmed real MM8 art - not a placeholder glyph), and clicking again reverts both.
GAME_TEST(MM8, CharacterRecordMagnifierTogglesSlotsView) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    // Mirrors UICharacter.cpp's `kMm8CharacterRecordMagnifierBox`.
    constexpr Recti kMagnifierBox = {603, 299, 33, 51};

    constexpr Sizei kPendingPlaceholderSize = {53, 52};
    for (const char *name : {"MAGNIF-B", "BACKHAND"}) {
        std::shared_ptr<GraphicsImage> tex = assets->getImage_Alpha(name);
        ASSERT_NE(tex, nullptr) << name << " failed to load at all - icons.lod missing?";
        EXPECT_NE(tex->size(), kPendingPlaceholderSize)
            << name << " resolved to the 'pending' placeholder glyph, not real art.";
    }

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_CHARACTERS);
    ASSERT_FALSE(ringscreenactive());

    auto *characterRecord = dynamic_cast<GUIWindow_CharacterRecord *>(pGUIWindow_CurrentMenu.get());
    ASSERT_NE(characterRecord, nullptr);
    ASSERT_NE(pCharacterScreen_DetalizBtn, nullptr);
    // `GUIWindow::CreateButton` stores `w+1`/`h+1` (legacy closed-interval `[uX,uZ]` semantics -
    // see its own comment in GUIWindow.cpp) - the button's real hitbox is one px wider/taller than
    // the size passed to `CreateButton`.
    EXPECT_EQ(pCharacterScreen_DetalizBtn->rect, Recti(kMagnifierBox.x, kMagnifierBox.y, kMagnifierBox.w + 1, kMagnifierBox.h + 1))
        << "The magnifier's clickable hitbox doesn't match where the icon is actually drawn.";

    RgbaImage beforeFrame;
    game.runGameRoutine([&] { beforeFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(beforeFrame));

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ChangeDetaliz, 0, 0);
    game.tick(5);
    EXPECT_TRUE(ringscreenactive()) << "Clicking the magnifier didn't toggle bRingsShownInCharScreen.";

    RgbaImage toggledFrame;
    game.runGameRoutine([&] { toggledFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(toggledFrame));

    int diffInDollBox = 0;
    for (int y = kDollBox.y; y < kDollBox.y + kDollBox.h; y++)
        for (int x = kDollBox.x; x < kDollBox.x + kDollBox.w; x++)
            if (beforeFrame[{x, y}] != toggledFrame[{x, y}])
                diffInDollBox++;
    EXPECT_GT(diffInDollBox, 500)
        << "Toggling the magnifier didn't visibly change the doll panel - only " << diffInDollBox
        << " pixels differ. Slots overlay may not actually be drawn.";

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ChangeDetaliz, 0, 0);
    game.tick(5);
    EXPECT_FALSE(ringscreenactive()) << "Clicking the magnifier again didn't toggle back.";

    RgbaImage backFrame;
    game.runGameRoutine([&] { backFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(backFrame));

    int diffFromOriginal = 0;
    for (int y = kDollBox.y; y < kDollBox.y + kDollBox.h; y++)
        for (int x = kDollBox.x; x < kDollBox.x + kDollBox.w; x++)
            if (beforeFrame[{x, y}] != backFrame[{x, y}])
                diffFromOriginal++;
    EXPECT_LT(diffFromOriginal, 20)
        << "Toggling back didn't restore the original doll panel frame - " << diffFromOriginal << " pixels still differ.";
}

GAME_TEST(MM8, CharacterRecordTabButtonRowRenders) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer to capture - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2227", ec);
    constexpr Recti kTabRowBox = {12, 340, 443 - 12, 26};
    RgbaImage tabRow = RgbaImage::uninitialized(kTabRowBox.w, kTabRowBox.h);
    for (int y = 0; y < kTabRowBox.h; y++)
        for (int x = 0; x < kTabRowBox.w; x++)
            tabRow[{x, y}] = frame[{kTabRowBox.x + x, kTabRowBox.y + y}];
    Blob tabRowPng = png::encode(tabRow);
    std::ofstream tabRowOut("test/output/jaj2227/tab-button-row.png", std::ios::binary);
    tabRowOut.write(reinterpret_cast<const char *>(tabRowPng.data()), static_cast<std::streamsize>(tabRowPng.size()));

    struct Check { const char *name; Pointi pos; };
    const std::vector<Check> checks = {
        {"but20u", {12, 340}}, {"but21u", {102, 340}}, {"but22h", {192, 340}},
        {"but23u", {282, 340}}, {"but24u", {371, 340}},
    };
    for (const Check &check : checks) {
        std::shared_ptr<GraphicsImage> tex = assets->getImage_ColorKeyFromEnglishDLOD(check.name);
        ASSERT_NE(tex, nullptr);
        const RgbaImage &img = tex->rgba();
        int matched = 0, total = 0;
        for (int y = 0; y < img.height(); y++) {
            for (int x = 0; x < img.width(); x++) {
                Color c = img[{x, y}];
                if (c.a == 0)
                    continue;
                total++;
                int fx = check.pos.x + x, fy = check.pos.y + y;
                if (fx < 0 || fx >= frame.width() || fy < 0 || fy >= frame.height())
                    continue;
                if (frame[{fx, fy}] == c)
                    matched++;
            }
        }
        double pct = total > 0 ? 100.0 * matched / total : 0.0;
        EXPECT_GT(pct, 95.0) << check.name << " doesn't render byte-for-byte at (" << check.pos.x
                             << "," << check.pos.y << ") - matched " << matched << "/" << total
                             << " opaque texels (" << pct << "%). Compare "
                                "test/output/jaj2227/tab-button-row.png.";
    }
}

GAME_TEST(MM8, OutdoorSkyIsPostCataclysmRed) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_GT(pParty->pCharacters.size(), 0);

    // Every real MM8 outdoor map's own `.odm` carries no sky override at all (checked all 14
    // shipped maps -, so this just confirms the MM8 gate in
    // `OutdoorLocation::Load` picked the real crimson-sky asset instead of MM7's blue `planskyN` rotation.
    EXPECT_EQ(pOutdoor->weather.skyTextureName, "sunsetclouds");

    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        return; // Pixel-level check below needs a real GL framebuffer.

    // The sky UV offset is `animTimer->time()`, which accumulates across every earlier GAME_TEST in the
    // same process, so the sampled patch (and its saturation) depended on the predecessors - shard 2/6's order gave
    // 0.2638 vs the 0.27 threshold, solo gave ~0.3. Pin the clock to a fixed value so the render is order-independent.
    Timer_MM7 pinnedTimer;
    snapshot(*animTimer, &pinnedTimer);
    const uint32_t savedTotalTime = pinnedTimer.totalGameTimeElapsed;
    pinnedTimer.totalGameTimeElapsed = 0;
    reconstruct(pinnedTimer, animTimer);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });

    // Give the clock back (plus what ran since the pin): later tests in this process must not see it rewound.
    snapshot(*animTimer, &pinnedTimer);
    pinnedTimer.totalGameTimeElapsed += savedTotalTime;
    reconstruct(pinnedTimer, animTimer);

    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);

    // Evidence dump - always written (pass or fail), same idiom as the other evidence dumps.
    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj2225", ec);
    Blob framePng = png::encode(frame);
    std::ofstream frameOut("test/output/jaj2225/outdoor-sky-frame.png", std::ios::binary);
    frameOut.write(reinterpret_cast<const char *>(framePng.data()), static_cast<std::streamsize>(framePng.size()));

    // Sky patch sampling: at the fixed default spawn (pinned solo-start position/facing), most of
    // the top of frame is occluded by palm-tree canopy - x:[520,640) y:[45,90) is the one patch confirmed
    // clear of trees/HUD in the evidence dump above. `r > g` cleanly separates the raw decoded texture's own
    // warm/cool hue even after this patch's real GL fog/lighting attenuation - measured directly against
    // this exact patch: 83.9% of its pixels satisfy `r > g` after this fix
    // (`sunsetclouds`), vs 12.9% before it (`plansky3`, real red control - git-revert the src fix and rerun
    // to reproduce). >50% keeps a wide margin on both sides of that gap.
    int redPixels = 0, totalSkyPixels = 0;
    float totalSaturation = 0.0f;
    for (int y = 45; y < 90; y++) {
        for (int x = 520; x < frame.width(); x++) {
            Color c = frame[{x, y}];
            totalSkyPixels++;
            if (c.r > c.g)
                redPixels++;
            totalSaturation += c.toHsvColorf().s;
        }
    }
    EXPECT_GT(redPixels, totalSkyPixels / 2)
        << "Rendered sky patch is not red/warm-dominant (" << redPixels << "/" << totalSkyPixels << " sampled "
           "pixels satisfy r>g) - still showing a blue MM7-style sky.";

    // The `r>g` check above only proves warm-*hued*, it doesn't catch a wash toward flat grey/mauve
    // (a colour can satisfy `r>g` while still reading as visually "grey", e.g. - see this
    // ticket's own two rounds, both of which passed the check above while QA/eyes-on rejected the render).
    // Guard the actual "vivid", not just "warm": mean HSV saturation over the same patch, measured directly
    // against this exact fix "Correction" section). The sky's UV animation is
    // real-time-based (not tick-based), so the exact value shifts with how much wall-clock time has elapsed
    // before this test runs (e.g. its position within a longer `--gtest_filter=MM8.*` run) - measured both
    // standalone and at the end of the full suite: without this fix, 0.196-0.247; with it, 0.296-0.377.
    // 0.27 sits in the real gap between those two measured ranges, not just a single sample.
    float meanSaturation = totalSaturation / totalSkyPixels;
    EXPECT_GT(meanSaturation, 0.27f)
        << "Rendered sky patch reads as washed-out/grey (mean HSV saturation " << meanSaturation << ") - "
           "should be vividly saturated, not just warm-hued.";
}

// ============================================================================
// HUD layering. The MM8 HUD used to paint over
// every full-screen window, and two top-bar buttons carried MM7's sprite<->action mapping.
// ============================================================================

namespace {

// Same recipe as GameTests_ScenarioReplay.cpp's neutralizeAmbientHostiles() - drops
// every non-friendly actor far below the map so CheckActors_proximity()'s 5120-unit outdoor
// radius can't block UIMSG_RestWindow with "THERE_ARE_HOSTILE_ENEMIES_NEAR" on a fresh spawn
// whose Dagger Wound neighbours aren't guaranteed friendly. Local copy: the replay-file helper
// is not shared across translation units.
void neutralizeMm8AmbientHostiles() {
    for (Actor &actor : pActors) {
        if (actor.GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY)
            actor.pos.z -= 1000000;
    }
}

// Exact-RGB key for the colour censuses below. 2D HUD blits are unfiltered, so a drawn sprite's
// pixels land in the framebuffer byte-for-byte - exact matching is precise, and the exclusions
// keep background-art coincidences out of the verdicts.
constexpr uint32_t packRgb(Color c) {
    return (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
}
} // namespace

// Defect A, part 1: MM8's top-bar scroll icon ("butn1u", {380,2}) must open the map/book screen.
// The buttons on the top bar used to keep MM7's actions, so the
// scroll opened the REST screen (founder item 1). Proven by clicking the real hitbox and asserting
// the screen that actually opens - not by asserting a message id.
GAME_TEST(MM8, TopBarButtonScrollOpensMapBook) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    ASSERT_NE(pBtn_MapBook, nullptr);
    EXPECT_EQ(pBtn_MapBook->rect.topLeft(), Pointi(380, 2));
    // MM8 has no cast-spell button in the row at all - the spellbook opens from the skull bookend
    // (pBtn_Skull). pBtn_CastSpell stays MM7-only since the rewiring.
    EXPECT_EQ(pBtn_CastSpell, nullptr);

    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_MapBook->rect.center().x, pBtn_MapBook->rect.center().y);
    game.tick(3);

    EXPECT_EQ(current_screen_type, SCREEN_BOOKS) << "Clicking MM8's top-bar scroll didn't open the map/book screen.";
    ASSERT_NE(pGUIWindow_CurrentMenu, nullptr);
    EXPECT_EQ(pGUIWindow_CurrentMenu->eWindowType, WindowType::WINDOW_MAPS_BOOK);
}

// Defect A, part 2: MM8's top-bar tent icon ("butn2u", {425,2}) must open the rest screen. Until
// this ticket it carried UIMSG_SpellBookWindow (MM7's cast-spell action), whose render is the
// founder's item-7 "dark screen". Same click-the-real-hitbox proof shape as above.
GAME_TEST(MM8, TopBarButtonTentOpensRest) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    ASSERT_NE(pBtn_Rest, nullptr);
    EXPECT_EQ(pBtn_Rest->rect.topLeft(), Pointi(425, 2));

    // UIMSG_RestWindow refuses with "hostile enemies near" otherwise (CheckActors_proximity).
    neutralizeMm8AmbientHostiles();

    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_Rest->rect.center().x, pBtn_Rest->rect.center().y);
    game.tick(3);

    EXPECT_EQ(current_screen_type, SCREEN_REST) << "Clicking MM8's top-bar tent didn't open the rest screen.";
    ASSERT_NE(pGUIWindow_CurrentMenu, nullptr);
    EXPECT_EQ(pGUIWindow_CurrentMenu->eWindowType, WindowType::WINDOW_REST);
}

// Drives every real control on the MM8 map/book parchment through the actual UI flow
// (click -> queued UIMSG -> handler) and asserts its real effect on engine state - not merely that
// a button exists. The right-column "book tab" destinations (medallion/dagger/hourglass/quill-
// scroll -> Maps/Quests/History/Autonotes) were identified by live-clicking the real original on
// the mac-host lane (win-shot.sh/oe-original.sh), not guessed from the icon shapes - see
//
GAME_TEST(MM8, MapBookControlsFunctionAndRouteCorrectly) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    ASSERT_EQ(current_screen_type, SCREEN_GAME);

    auto clickCenterOf = [&](GUIButton *button) {
        ASSERT_NE(button, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, button->rect.center().x, button->rect.center().y);
    };

    ASSERT_NE(pBtn_MapBook, nullptr);
    clickCenterOf(pBtn_MapBook);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_BOOKS);
    ASSERT_NE(pGUIWindow_CurrentMenu, nullptr);
    ASSERT_EQ(pGUIWindow_CurrentMenu->eWindowType, WindowType::WINDOW_MAPS_BOOK);

    // Location title: the parchment always names the currently-loaded map.
    ASSERT_NE(engine->_currentLoadedMapId, MAP_INVALID);
    EXPECT_FALSE(pMapTable->pInfos[engine->_currentLoadedMapId].name.empty())
        << "Expected a non-empty location title for the currently-loaded map.";

    // --- clicking dead parchment space (the map viewport interior, no button there) is a no-op:
    // no WARNING+ log line, no screen change, no stray hit resolving on an MM7-positioned hitbox
    // underneath (MM7-position class) --------------------------------------------------------
    {
        LogHygieneScope logHygiene;
        game.pressAndReleaseButton(BUTTON_LEFT, 200, 200);
        game.tick(2);
        EXPECT_TRUE(logHygiene.messages().empty())
            << "Clicking empty parchment space logged " << logHygiene.messages().size()
            << " WARNING+ line(s), first: "
            << (logHygiene.messages().empty() ? "" : logHygiene.messages().front());
    }
    EXPECT_EQ(current_screen_type, SCREEN_BOOKS) << "Clicking empty parchment space should not change screens.";
    ASSERT_NE(pGUIWindow_CurrentMenu, nullptr);
    EXPECT_EQ(pGUIWindow_CurrentMenu->eWindowType, WindowType::WINDOW_MAPS_BOOK);

    // --- zoom in changes viewparams->uMapBookMapZoom --------------------------------------------
    // GetMapViewMinMaxOffset() (Viewport.cpp) gives ZERO pan headroom at the default minimum zoom
    // (the whole small island fits in the viewport at that level, matching project data
    // map.png) - zoom in first so the N/S/E/W pan assertions below have real room to move.
    unsigned int zoomAtOpen = viewparams->uMapBookMapZoom;
    clickCenterOf(pBtn_Book_1);  // zoom in
    game.tick(2);
    EXPECT_GT(viewparams->uMapBookMapZoom, zoomAtOpen) << "Zoom-in should increase uMapBookMapZoom.";
    unsigned int zoomedIn = viewparams->uMapBookMapZoom;

    // --- N/S/E/W pan changes viewparams->sViewCenterX/Y, while zoomed in -----------------------
    int centerXAtStart = viewparams->sViewCenterX;
    int centerYAtStart = viewparams->sViewCenterY;
    clickCenterOf(pBtn_Book_5);  // scroll east (right)
    game.tick(2);
    EXPECT_NE(viewparams->sViewCenterX, centerXAtStart) << "Scroll-east (compass E) should pan sViewCenterX.";
    int centerXAfterEast = viewparams->sViewCenterX;
    clickCenterOf(pBtn_Book_6);  // scroll west (left)
    game.tick(2);
    EXPECT_NE(viewparams->sViewCenterX, centerXAfterEast) << "Scroll-west (compass W) should pan sViewCenterX away from its post-east value.";

    clickCenterOf(pBtn_Book_3);  // scroll north (up)
    game.tick(2);
    EXPECT_NE(viewparams->sViewCenterY, centerYAtStart) << "Scroll-north (compass N) should pan sViewCenterY.";
    int centerYAfterNorth = viewparams->sViewCenterY;
    clickCenterOf(pBtn_Book_4);  // scroll south (down)
    game.tick(2);
    EXPECT_NE(viewparams->sViewCenterY, centerYAfterNorth) << "Scroll-south (compass S) should pan sViewCenterY away from its post-north value.";

    // --- zoom out changes viewparams->uMapBookMapZoom -------------------------------------------
    clickCenterOf(pBtn_Book_2);  // zoom out
    game.tick(2);
    EXPECT_LT(viewparams->uMapBookMapZoom, zoomedIn) << "Zoom-out should decrease uMapBookMapZoom.";

    // --- coordinate readout tracks the party's real position -----------------------------------
    // MapBook.cpp's own Update() formats this string fresh every frame straight from pParty->pos -
    // proving the underlying data changes when the party moves is what "updates as the party
    // moves" means; a pixel-level OCR of the drawn text isn't needed to prove this wiring.
    Vec3f posBefore = pParty->pos;
    auto coordsBefore = localization->format(LSTR_X_D_Y_D, static_cast<int>(posBefore.x), static_cast<int>(posBefore.y));
    pParty->pos += Vec3f(500, 500, 0);
    auto coordsAfter = localization->format(LSTR_X_D_Y_D, static_cast<int>(pParty->pos.x), static_cast<int>(pParty->pos.y));
    EXPECT_NE(coordsBefore, coordsAfter) << "Coordinate readout string should change when the party moves.";
    pParty->pos = posBefore;

    // --- the right-column tab buttons open the right book, and every one has a way back --------
    struct TabCheck { std::string_view label; std::string_view buttonId; WindowType expected; };
    const std::vector<TabCheck> tabs = {
        {"quests", "Book_TabQuests", WindowType::WINDOW_QUEST_BOOK},
        {"autonotes", "Book_TabAutonotes", WindowType::WINDOW_AUTONOTES_BOOK},
        {"history", "Book_TabHistory", WindowType::WINDOW_JOURNAL_BOOK},
    };
    for (const TabCheck &tab : tabs) {
        SCOPED_TRACE(tab.label);
        GUIButton *tabButton = findButtonById(tab.buttonId);
        ASSERT_NE(tabButton, nullptr) << "Expected a live tab button with id '" << tab.buttonId << "'.";
        clickCenterOf(tabButton);
        game.tick(2);
        ASSERT_EQ(current_screen_type, SCREEN_BOOKS);
        EXPECT_EQ(pGUIWindow_CurrentMenu->eWindowType, tab.expected);

        // Back to the map book via its own tab (the medallion) before checking the next one.
        GUIButton *mapsTab = findButtonById("Book_TabMaps");
        ASSERT_NE(mapsTab, nullptr);
        clickCenterOf(mapsTab);
        game.tick(2);
        ASSERT_EQ(current_screen_type, SCREEN_BOOKS);
        EXPECT_EQ(pGUIWindow_CurrentMenu->eWindowType, WindowType::WINDOW_MAPS_BOOK);
    }

    // --- Close returns to exploration -----------------------------------------------------------
    GUIButton *closeButton = findButtonById("Book_Close");
    ASSERT_NE(closeButton, nullptr);
    clickCenterOf(closeButton);
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_GAME) << "Close should return to exploration.";
}

// GUIWindow_Book's shared ctor draws the real MM8 Close
// plaque (ui_exit_cancel_button_background/"c_close_up") at MM7's inherited {471,445} slot,
// BEFORE this screen's own background fill (DrawBook_Map_sub) paints over it unconditionally -
// so it was completely invisible despite the button itself routing clicks correctly (proven by
// MapBookControlsFunctionAndRouteCorrectly above). Fixed in MapBook.cpp by re-drawing it last, at
// its real pixel-matched position - this test proves the asset is actually ON SCREEN at
// that position, not just that clicking its rect works.
GAME_TEST(MM8, MapBookCloseButtonRendersRealMm8Asset) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    ASSERT_NE(pBtn_MapBook, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_MapBook->rect.center().x, pBtn_MapBook->rect.center().y);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_BOOKS);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);

    ASSERT_NE(ui_exit_cancel_button_background, nullptr);
    const RgbaImage &tex = ui_exit_cancel_button_background->rgba();
    constexpr Pointi kExpectedPos{555, 445};
    int matched = 0, total = 0;
    for (int y = 0; y < tex.height(); y++) {
        for (int x = 0; x < tex.width(); x++) {
            Color c = tex[{x, y}];
            if (c.a == 0)
                continue;
            total++;
            int fx = kExpectedPos.x + x, fy = kExpectedPos.y + y;
            if (fx < 0 || fx >= frame.width() || fy < 0 || fy >= frame.height())
                continue;
            if (packRgb(frame[{fx, fy}]) == packRgb(c))
                matched++;
        }
    }
    double pct = total > 0 ? 100.0 * matched / total : 0.0;
    EXPECT_GT(pct, 70.0) << "Close button asset not found at its real MM8 position (" << pct
        << "% matched) - the map screen's own background fill may be painting over it again.";
}

// Shared by the tests below - same positional exact-colour-match recipe as
// MapBookCloseButtonRendersRealMm8Asset above, factored out since 5 more screens need the
// identical check, just at their own (screen-specific) measured position.
double closeButtonMatchPct(const RgbaImage &frame, Pointi expectedPos) {
    if (ui_exit_cancel_button_background == nullptr)
        return 0.0;
    const RgbaImage &tex = ui_exit_cancel_button_background->rgba();
    int matched = 0, total = 0;
    for (int y = 0; y < tex.height(); y++) {
        for (int x = 0; x < tex.width(); x++) {
            Color c = tex[{x, y}];
            if (c.a == 0)
                continue;
            total++;
            int fx = expectedPos.x + x, fy = expectedPos.y + y;
            if (fx < 0 || fx >= frame.width() || fy < 0 || fy >= frame.height())
                continue;
            if (packRgb(frame[{fx, fy}]) == packRgb(c))
                matched++;
        }
    }
    return total > 0 ? 100.0 * matched / total : 0.0;
}

// Quest/
// Autonotes/Journal are reachable from the map book's own right-hand tab column
// (CreateMm8BookTabColumn/DrawMm8BookTabColumn) - table-driven since the check itself is
// identical across all 3, all at the same real position as the map screen's own
// (verified by brute-force template match against their own project data captures,
// see each <Screen>Book.cpp's own kMm8...CloseButtonPos comment).
GAME_TEST(MM8, QuestAutonotesJournalCloseButtonRendersRealMm8Asset) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    ASSERT_NE(pBtn_MapBook, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_MapBook->rect.center().x, pBtn_MapBook->rect.center().y);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_BOOKS);

    auto clickCenterOf = [&](GUIButton *button) {
        ASSERT_NE(button, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, button->rect.center().x, button->rect.center().y);
    };

    struct TabCheck { std::string_view label; std::string_view buttonId; WindowType expected; };
    const std::vector<TabCheck> tabs = {
        {"quests", "Book_TabQuests", WindowType::WINDOW_QUEST_BOOK},
        {"autonotes", "Book_TabAutonotes", WindowType::WINDOW_AUTONOTES_BOOK},
        {"history", "Book_TabHistory", WindowType::WINDOW_JOURNAL_BOOK},
    };
    for (const TabCheck &tab : tabs) {
        SCOPED_TRACE(tab.label);
        GUIButton *tabButton = findButtonById(tab.buttonId);
        ASSERT_NE(tabButton, nullptr) << "Expected a live tab button with id '" << tab.buttonId << "'.";
        clickCenterOf(tabButton);
        game.tick(2);
        ASSERT_EQ(current_screen_type, SCREEN_BOOKS);
        ASSERT_EQ(pGUIWindow_CurrentMenu->eWindowType, tab.expected);

        RgbaImage frame;
        game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
        ASSERT_EQ(frame.width(), 640);
        ASSERT_EQ(frame.height(), 480);
        double pct = closeButtonMatchPct(frame, {555, 445});
        EXPECT_GT(pct, 70.0) << "Close button asset not found at its real MM8 position (" << pct
            << "% matched) on the " << tab.label << " screen - its own background fill may be "
            << "painting over it again.";

        GUIButton *mapsTab = findButtonById("Book_TabMaps");
        ASSERT_NE(mapsTab, nullptr);
        clickCenterOf(mapsTab);
        game.tick(2);
        ASSERT_EQ(current_screen_type, SCREEN_BOOKS);
    }
}

// Lloyds Beacon and Town Portal are reached via spell cast (SPELL_WATER_LLOYDS_BEACON/
// SPELL_WATER_TOWN_PORTAL), not the map book's own tab column. Reaches each screen by posting
// UIMSG_OnCastLloydsBeacon/UIMSG_OnCastTownPortal directly - the exact same message
// `CastSpellInfoHelpers::castSpell()` itself posts once a real cast succeeds
// (src/Engine/Spells/CastSpellInfo.cpp) - same `ui-msg` do-verb shortcut this ticket's own
// project data uses, and the same idiom
// `execUiMsg`/`uiMessageTypeByName` (GameTests_ScenarioReplay.cpp) already proved byte-identical
// to the retail original's own scheme. Avoids driving the full spellbook-UI
// click flow (`game.castSpell()`), which isn't what this test is proving and hit an unrelated
// MM8 spellbook school-tab hitbox overlap. Town Portal's own real position is NOT the
// same as every other screen's - see TownPortalBook.cpp's own
// kMm8TownPortalCloseButtonPos comment for the brute-force template match that found this.
GAME_TEST(MM8, LloydsAndTownPortalCloseButtonRendersRealMm8Asset) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);

    auto checkCloseButton = [&](std::string_view label, UIMessageType openMsg, WindowType expected, Pointi expectedPos) {
        SCOPED_TRACE(label);
        engine->_messageQueue->addMessageCurrentFrame(openMsg, Pid::character(0).packed(), 0);
        game.tick(5);
        ASSERT_EQ(current_screen_type, SCREEN_BOOKS);
        ASSERT_NE(pGUIWindow_CurrentMenu, nullptr);
        ASSERT_EQ(pGUIWindow_CurrentMenu->eWindowType, expected);

        RgbaImage frame;
        game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
        ASSERT_EQ(frame.width(), 640);
        ASSERT_EQ(frame.height(), 480);
        double pct = closeButtonMatchPct(frame, expectedPos);
        EXPECT_GT(pct, 70.0) << "Close button asset not found at its real MM8 position (" << pct
            << "% matched) on the " << label << " screen - its own background fill may be "
            << "painting over it again.";

        GUIButton *closeButton = findButtonById("Book_Close");
        ASSERT_NE(closeButton, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, closeButton->rect.center().x, closeButton->rect.center().y);
        game.tick(3);
        EXPECT_EQ(current_screen_type, SCREEN_GAME) << "Close should return to exploration.";
    };

    checkCloseButton("lloyds beacon", UIMSG_OnCastLloydsBeacon, WindowType::WINDOW_LLOYDS_BEACON, {555, 445});
    checkCloseButton("town portal", UIMSG_OnCastTownPortal, WindowType::WINDOW_TOWN_PORTAL, {553, 448});
}

// The layer criterion as an executable check ("layers crawling over each other"). Walks a table of
// full-screen windows and asserts, per screen, that neither the opaque 640x29 "topbar" nor the
// minimap frame art is painted over it. Two detectors, each chosen for what it can actually
// distinguish:
//  - topbar: exact-colour census over rows 0..28 of colours unique to the bar (minus HUD elements
//    that legitimately draw on some of these screens - the food/gold strip survives right-panel
//    overlays), since a leak blits the bar across the whole band;
//  - minimap frame: exact-position match of the sprite at its production coordinates - a free
//    colour census false-positives here because the windows' parchment/menu art shares most of
//    mapframe's bronze palette (measured), while a real leak would blit byte-for-byte at its own
//    position like every other DrawQuad2D.
// A positive control on the world screen proves both classifiers actually see the HUD when it
// should be there - the test cannot pass vacuously.
//
// Sibling tickets: append a row to `screens` below; do not fork the loop.
GAME_TEST(MM8, HudHiddenOnFullScreenWindows) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    auto packColor = [](Color c) -> uint32_t {
        return packRgb(c);
    };
    auto opaqueColors = [](Ptr<GraphicsImage> img) {
        std::unordered_set<uint32_t> result;
        if (img != nullptr)
            for (Color c : img->rgba().pixels())
                if (c.a != 0)
                    result.insert(packRgb(c));
        return result;
    };

    game.startNewGame();
    game.tick(5);

    // --- classifier setup --------------------------------------------------
    ASSERT_NE(game_ui_top_bar_bg, nullptr);
    ASSERT_NE(game_ui_minimap_frame, nullptr);
    ASSERT_NE(game_ui_portrait_ring, nullptr);

    std::vector<std::shared_ptr<GraphicsImage>> topBarExcludes;
    for (const std::shared_ptr<GraphicsImage> &img : {game_ui_scorebg, game_ui_topbar_figurine, game_ui_compass_frame,
                               game_ui_topbar_skull})
        topBarExcludes.push_back(img);
    for (GUIButton *button : {pBtn_MapBook, pBtn_Rest, pBtn_QuickReference, pBtn_GameSettings})
        if (button && !button->vTextures.empty())
            topBarExcludes.push_back(button->vTextures[0]);

    auto exclusiveColors = [&](Ptr<GraphicsImage> sprite, const std::vector<std::shared_ptr<GraphicsImage>> &excludes) {
        std::unordered_set<uint32_t> colors = opaqueColors(sprite);
        for (const std::shared_ptr<GraphicsImage> &exclude : excludes)
            for (uint32_t c : opaqueColors(exclude))
                colors.erase(c);
        return colors;
    };
    std::unordered_set<uint32_t> topBarColors = exclusiveColors(game_ui_top_bar_bg, topBarExcludes);

    constexpr Recti kTopRows{0, 0, 640, 29};           // "topbar" footprint (kMm8TopBarBgPos + size)
    auto countPixelsIn = [&](const RgbaImage &frame, Recti region, const std::unordered_set<uint32_t> &colors) {
        int matched = 0;
        for (int y = region.y; y < region.y + region.h && y < frame.height(); y++)
            for (int x = region.x; x < region.x + region.w && x < frame.width(); x++)
                if (colors.count(packColor(frame[{x, y}])))
                    matched++;
        return matched;
    };

    // The minimap-frame band needs a different detector: a free colour census over the whole
    // 159x113 rect false-positives on these windows - their parchment/menu art shares most of
    // mapframe's bronze palette (measured: 667..1189 census px on windows where nothing HUD-shaped
    // is drawn at all). Since a HUD leak would blit the sprite at its exact production coordinates,
    // exact-position matching is the sharp predicate: drawn => every opaque texel lands on its own
    // colour byte-for-byte (minus the few overlaid by the arrow/zoom buttons); not drawn => only
    // positional colour coincidences with the window art underneath.
    constexpr Pointi kMapFramePos{481, 367};  // the measured "mapframe" position
    // Same exact-position idiom for the bottom party-bar family, keyed on the portrait
    // ring ("selring") rather than the "basebar" background it sits on top of - basebar is itself
    // party-bar chrome, but ~60% of its own footprint is legitimately covered by other opaque
    // sprites drawn over it even on the world-screen positive control (the minimap frame's own
    // bottom-right corner, the portrait/banners/HP-SP-bar-frame), which sank a basebar-keyed
    // detector's own control row to 38% - below any believable "hidden" threshold. The ring is the
    // LAST thing GameUI_DrawPortraits() draws (UIGame.cpp) and nothing else lands on its footprint
    // afterward, so it stays fully unoccluded whenever the family is visible at all. Position
    // mirrors production's own kMm8PortraitX/Y (UIGame.cpp).
    constexpr Pointi kPortraitRingPos{19, 389};

    // --- the screen table ---------------------------------------------------
    struct ScreenSpec {
        const char *label;
        ScreenType expectedScreen;
        bool hudExpected;     // true only for the world-screen positive control (compass/command
                               // icons/minimap frame - these track mm8HudVisible(), SCREEN_GAME only)
        bool topBarExpected;  // independent of hudExpected: the food/gold strip tracks the wider
                               // mm8ScoreStripVisible() (mm8HudVisible() OR a right-panel screen
                               // like NPC dialogue/character-record - the canon-verified
                               // correction, see GUIWindow.h's mm8ScoreStripVisible doc comment)
                               // The bottom party-bar family (basebar/portraits/HP-SP
                               // bars/selection ring/hireling slots/party-spell icons) is gated on
                               // this SAME mm8ScoreStripVisible() predicate as the topbar strip
                               // (Engine::DrawGUI(), canon-confirmed - see the ticket), so no
                               // separate bool is needed here: reusing topBarExpected for the
                               // bottom-band assertion below is deliberate, not an oversight.
        std::function<void()> enter;
    };
    std::vector<ScreenSpec> screens;

    auto backToGame = [&] {
        for (int i = 0; i < 4 && current_screen_type != SCREEN_GAME; i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(3);
        }
        ASSERT_EQ(current_screen_type, SCREEN_GAME);
    };
    auto clickCenterOf = [&](GUIButton *button) {
        ASSERT_NE(button, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, button->rect.center().x, button->rect.center().y);
    };

    screens.push_back({"world-exploration(control)", SCREEN_GAME, true, true, [] {}});
    screens.push_back({"esc-game-menu", SCREEN_MENU, false, false, [&] {
                          backToGame();
                          game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
                      }});
    screens.push_back({"quick-reference-party-stats", SCREEN_QUICK_REFERENCE, false, false, [&] {
                          backToGame();
                          clickCenterOf(pBtn_QuickReference);
                      }});
    // SCREEN_CHARACTERS is one of _44100D_should_alter_right_panel()'s screens, so the food/gold
    // strip stays up per mm8ScoreStripVisible() - canon-confirmed (project data
    // haleyther-record.png shows the strip top-left); only the compass/command-icons/minimap
    // (mm8HudVisible(), SCREEN_GAME-only) are expected hidden here.
    screens.push_back({"character-record-inventory", SCREEN_CHARACTERS, false, true, [&] {
                          backToGame();
                          game.goToInventory(0);
                      }});
    screens.push_back({"spellbook-via-skull-bookend", SCREEN_SPELL_BOOK, false, false, [&] {
                          backToGame();
                          clickCenterOf(pBtn_Skull);
                      }});
    screens.push_back({"map-book-via-scroll-button", SCREEN_BOOKS, false, false, [&] {
                          backToGame();
                          clickCenterOf(pBtn_MapBook);
                      }});
    screens.push_back({"rest-screen-via-tent-button", SCREEN_REST, false, false, [&] {
                          backToGame();
                          neutralizeMm8AmbientHostiles();
                          clickCenterOf(pBtn_Rest);
                      }});
    // S'ton's intro dialogue has no proximity gate at all - it's a plain daily EVENT_OnTimer at
    // 10am (byte-decoded out01.evt event 500), and a fresh new game spawns at 9am. So
    // advancing playing_time past 10:00 opens the real free-roam dialogue screen deterministically.
    // SCREEN_NPC_DIALOGUE is also a _44100D_should_alter_right_panel() screen - canon-confirmed
    // (project data shows the food/gold strip top-left).
    screens.push_back({"npc-dialogue-ston-timer", SCREEN_NPC_DIALOGUE, false, true, [&] {
                          backToGame();
                          pParty->GetPlayingTime() += Duration::fromHours(1) + Duration::fromMinutes(10);
                          game.tick(5);
                      }});

    // Same `ui-msg` verbs project data already exercises
    // (Game_Open{Save,Load,Options}Dialog) - posted directly through engine->_messageQueue, the
    // exact queue a real button click's own handler posts through (same primitive execUiMsg()
    // uses, GameTests_ScenarioReplay.cpp). GameMenuButton first: these 3 messages are only
    // handled inside Menu::EventLoop(), which only runs while current_screen_type is already one
    // of SCREEN_MENU/SAVEGAME/LOADGAME/OPTIONS/... (Game.cpp) - so a bare ESC into the menu is a
    // prerequisite, not a redundant step. All three are full-screen parchment/slate windows with
    // no chrome of their own over the bottom band - none of the compass/minimap/topbar/bottom-bar
    // family should survive.
    auto openViaUiMsg = [&](UIMessageType openMsg) {
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_GameMenuButton, 0, 0);
        game.tick(3);
        engine->_messageQueue->addMessageCurrentFrame(openMsg, 0, 0);
        game.tick(5);
    };
    screens.push_back({"save-dialog-ingame", SCREEN_SAVEGAME, false, false, [&] {
                          backToGame();
                          openViaUiMsg(UIMSG_Game_OpenSaveGameDialog);
                      }});
    screens.push_back({"load-dialog-ingame", SCREEN_LOADGAME, false, false, [&] {
                          backToGame();
                          openViaUiMsg(UIMSG_Game_OpenLoadGameDialog);
                      }});
    screens.push_back({"game-options-controls", SCREEN_OPTIONS, false, false, [&] {
                          backToGame();
                          openViaUiMsg(UIMSG_Game_OpenOptionsDialog);
                      }});

    // --- walk it ------------------------------------------------------------
    // Topbar band thresholds from the measured separation on this exact run's own control row:
    // world screen 1555 exclusive px vs <=151 on every HUD-hidden window. The minimap band is
    // percentage-based (see spriteMatchesFramePct). Its thresholds are set in the loop from
    // kFrameDrawnPctMin/kFrameHiddenPctMax.
    constexpr int kTopBarHiddenMaxPx = 400;
    constexpr int kTopBarVisibleMinPx = 1000;
    constexpr double kFrameDrawnPctMin = 70.0;
    constexpr double kFrameHiddenPctMax = 30.0;

    // Every walked screen is archived for eyes-on review: the numeric bands
    // below prove absence of the two named HUD sprites, the dumps let a human see the whole screen.
    std::error_code dumpEc;
    std::filesystem::create_directories("test/output/jaj2374", dumpEc);
    auto dumpFrame = [](const std::string &path, const RgbaImage &image) {
        Blob png = png::encode(image);
        std::ofstream f(path, std::ios::binary);
        f.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
    };

    for (const ScreenSpec &spec : screens) {
        SCOPED_TRACE(spec.label);
        spec.enter();
        game.tick(2);

        RgbaImage frame;
        game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
        ASSERT_EQ(frame.width(), 640);
        ASSERT_EQ(frame.height(), 480);
        ASSERT_TRUE(assertFrameNotBlank(frame));
        dumpFrame("test/output/jaj2374/" + std::string(spec.label) + ".png", frame);

        int topPx = countPixelsIn(frame, kTopRows, topBarColors);
        double framePct = spriteMatchesFramePct(frame, game_ui_minimap_frame, kMapFramePos, 0.0);
        double bottomPct = spriteMatchesFramePct(frame, game_ui_portrait_ring, kPortraitRingPos, 0.0);
        MM_INFO("[MapFrame] {}: screenType={} topbar-exclusive px={} mapframe positional match={:.1f}% "
                     "bottom-bar positional match={:.1f}%",
                     spec.label, static_cast<int>(current_screen_type), topPx, framePct, bottomPct);

        EXPECT_EQ(current_screen_type, spec.expectedScreen)
            << "Navigation to '" << spec.label << "' failed - reached screen type "
            << static_cast<int>(current_screen_type) << " instead; the HUD verdict below is for the wrong screen.";

        if (spec.topBarExpected && spec.hudExpected) {
            EXPECT_GT(topPx, kTopBarVisibleMinPx)
                << "Positive control failed: topbar art not detected on the world screen (" << topPx
                << " px) - the classifier is broken, every verdict below is void.";
        } else if (spec.topBarExpected) {
            EXPECT_GT(topPx, kTopBarVisibleMinPx)
                << "'" << spec.label << "': food/gold strip not detected (" << topPx
                << " px) - expected visible via mm8ScoreStripVisible() on this screen.";
        } else {
            EXPECT_LT(topPx, kTopBarHiddenMaxPx)
                << "'" << spec.label << "': found " << topPx << " topbar-exclusive pixels in rows 0..28 - "
                   "the exploration top bar still paints over this full-screen window.";
        }

        if (spec.hudExpected) {
            EXPECT_GT(framePct, kFrameDrawnPctMin)
                << "Positive control failed: minimap-frame art not detected at its own position on the "
                   "world screen (" << framePct << "%) - the classifier is broken, every 'hidden' verdict "
                   "below is void.";
        } else {
            EXPECT_LT(framePct, kFrameHiddenPctMax)
                << "'" << spec.label << "': minimap-frame art matches at its exact position (" << framePct
                << "% of opaque texels) - the exploration minimap still paints over this full-screen window.";
        }

        // The bottom party-bar family (basebar/portraits/HP-SP bars/selection
        // ring/hireling slots/party-spell icons, gated together in Engine::DrawGUI()) tracks the
        // SAME mm8ScoreStripVisible() predicate as the topbar strip, so it reuses topBarExpected
        // rather than a separate bool - see the ScreenSpec comment above. The portrait ring is the
        // detector (see kPortraitRingPos above for why), but a positive match proves the whole
        // family drew, since the ring is the LAST thing GameUI_DrawPortraits() paints.
        if (spec.topBarExpected && spec.hudExpected) {
            EXPECT_GT(bottomPct, kFrameDrawnPctMin)
                << "Positive control failed: bottom party-bar chrome (portrait ring) not detected at "
                   "its own position on the world screen (" << bottomPct << "%) - the classifier is "
                   "broken, every verdict below is void.";
        } else if (spec.topBarExpected) {
            EXPECT_GT(bottomPct, kFrameDrawnPctMin)
                << "'" << spec.label << "': bottom party-bar chrome (portrait ring) not detected ("
                << bottomPct << "%) - expected visible via mm8ScoreStripVisible() on this screen.";
        } else {
            EXPECT_LT(bottomPct, kFrameHiddenPctMax)
                << "'" << spec.label << "': bottom party-bar chrome (portrait ring) matches at its "
                   "exact position (" << bottomPct << "% of opaque texels) - the exploration bottom "
                   "bar (portraits/HP-SP bars/selection ring) still paints over this full-screen window.";
        }
    }
}

// House-interior screens (shop/trainer/guild, `SCREEN_HOUSE`/`SCREEN_SHOP_INVENTORY`)
// are one of `PauseGameDrawing()`'s screens (Engine.cpp) - entering one freezes `drawWorld()`'s 3D
// redraw and leaves the LAST rendered frame sitting in the framebuffer (intentional: the
// frozen room scene is supposed to stay visible around the dialogue panel, e.g. project data
// truemettle-learn-skills/step2.png shows the blacksmith's own forge interior behind the option
// list). That last frame is captured while the party was still walking around in free-roam
// (`SCREEN_GAME`, `mm8HudVisible()` true), so it has the exploration-only compass cartouche,
// left bookend figurine and the four top-bar button icons baked into it as 2D overlay pixels -
// and since `GameUI_DrawCompass()`/`GameUI_DrawCommandIcons()` correctly stop drawing there once
// the screen becomes `SCREEN_HOUSE`, nothing ever overwrites those baked-in ghosts
// again. `HudHiddenOnFullScreenWindows` above doesn't catch this: its topbar census only measures
// colours EXCLUSIVE to the "topbar" chrome asset (explicitly excluding compass/figurine/button
// colours from the set), so a frozen ghost of exactly those sprites is invisible to it. This test
// uses `spriteMatchesFramePct` with an exact match (exact-position match is
// the sharp predicate - free colour census false-positives against the room art's shared bronze/
// wood palette) against the compass frame, figurine and all 5 top-bar buttons specifically.
GAME_TEST(MM8, HouseInteriorHasNoStaleWorldHudGhosts) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    // Walk a few real free-roam frames so the compass/figurine/buttons are actually drawn (baking
    // them into the framebuffer) before the house-entry freeze - this is what a real playthrough
    // does (control-frame recipe), not a synthetic setup.
    ASSERT_EQ(current_screen_type, SCREEN_GAME);
    game.tick(5);

    ASSERT_NE(game_ui_compass_frame, nullptr);
    ASSERT_NE(game_ui_topbar_figurine, nullptr);
    ASSERT_NE(pBtn_MapBook, nullptr);
    ASSERT_NE(pBtn_Rest, nullptr);
    ASSERT_NE(pBtn_QuickReference, nullptr);
    ASSERT_NE(pBtn_GameSettings, nullptr);
    ASSERT_NE(pBtn_Skull, nullptr);

    // Positive control: right before entering the house, every one of these sprites must actually
    // be on screen at its production position - otherwise the classifier below is void.
    RgbaImage worldFrame;
    game.runGameRoutine([&] { worldFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(worldFrame));
    EXPECT_GT(spriteMatchesFramePct(worldFrame, game_ui_compass_frame, {295, 4}, 0.0), 70.0)
        << "Positive control failed: compass frame not detected on the world screen - the classifier is broken.";
    EXPECT_GT(spriteMatchesFramePct(worldFrame, game_ui_topbar_figurine, {0, 0}, 0.0), 70.0)
        << "Positive control failed: top-bar figurine not detected on the world screen - the classifier is broken.";
    EXPECT_GT(spriteMatchesFramePct(worldFrame, pBtn_MapBook->vTextures[0], pBtn_MapBook->rect.topLeft(), 0.0), 70.0)
        << "Positive control failed: scroll button not detected on the world screen - the classifier is broken.";

    // CreateHouseUI() now forces one drawWorld()/drawHUD() redraw pass of its own (the
    // fix under test) - that touches GL, which must run on the game thread, same as
    // MakeFullScreenshot below (see project notes).
    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
        if (entered)
            createHouseUI(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
    });
    ASSERT_TRUE(entered) << "True Mettle should be open at new-game start time.";
    game.tick(5);
    ASSERT_EQ(current_screen_type, SCREEN_HOUSE);
    ASSERT_TRUE(window_SpeakInHouse);

    RgbaImage houseFrame;
    game.runGameRoutine([&] { houseFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(houseFrame));
    std::error_code dumpEc;
    std::filesystem::create_directories("test/output/jaj2408", dumpEc);
    Blob png = png::encode(houseFrame);
    std::ofstream f("test/output/jaj2408/house-interior.png", std::ios::binary);
    f.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));

    constexpr double kGhostPctMax = 30.0;
    double compassPct = spriteMatchesFramePct(houseFrame, game_ui_compass_frame, {295, 4}, 0.0);
    double figurinePct = spriteMatchesFramePct(houseFrame, game_ui_topbar_figurine, {0, 0}, 0.0);
    MM_INFO("[HouseInterior] house-interior: compass={:.1f}% figurine={:.1f}%", compassPct, figurinePct);
    EXPECT_LT(compassPct, kGhostPctMax)
        << "Stale compass cartouche detected on the house-interior screen (" << compassPct << "% positional match) - "
           "a pre-transition world frame is leaking through the ungated top band.";
    EXPECT_LT(figurinePct, kGhostPctMax)
        << "Stale top-bar figurine detected on the house-interior screen (" << figurinePct << "% positional match) - "
           "a pre-transition world frame is leaking through the ungated top band.";

    for (GUIButton *button : {pBtn_MapBook, pBtn_Rest, pBtn_QuickReference, pBtn_GameSettings, pBtn_Skull}) {
        ASSERT_FALSE(button->vTextures.empty());
        double pct = spriteMatchesFramePct(houseFrame, button->vTextures[0], button->rect.topLeft(), 0.0);
        MM_INFO("[HouseInterior] house-interior: button '{}' at ({},{}) = {:.1f}%", button->id,
                     button->rect.topLeft().x, button->rect.topLeft().y, pct);
        EXPECT_LT(pct, kGhostPctMax)
            << "Stale top-bar button '" << button->id << "' detected on the house-interior screen (" << pct
            << "% positional match) - a pre-transition world frame is leaking through the ungated top band.";
    }
}

// The quick-reference (party stats) screen must show exactly the
// characters actually in the party, not MM7's fixed 4-slot pCharacters array - proven by starting
// a fresh (solo, 1-character) MM8 game, opening the screen for real via its own top-bar button,
// and checking which of the 5 real MM8 column slots (measured 108px pitch,
// starting at x=89) actually got a name drawn on screen. This deliberately renders and inspects
// pixels rather than just re-asserting Party::activeCharacterCount() - that would only prove the
// fix's own input, not that the draw loop actually stopped populating the other columns.
GAME_TEST(MM8, QuickReferenceShowsOnlyRealPartyRoster) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    ASSERT_EQ(pParty->activeCharacterCount(), 1) << "fixture assumption: a fresh MM8 game is solo.";

    ASSERT_NE(pBtn_QuickReference, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_QuickReference->rect.center().x, pBtn_QuickReference->rect.center().y);
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_QUICK_REFERENCE);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    uint32_t nameColor = packRgb(ui_character_header_text_color);
    // Name row is drawn via DrawTextInRect({pX, 18}, ..., 99, 0) - scan a band tall enough to
    // catch the glyphs regardless of exact font metrics.
    auto columnHasName = [&](int columnIndex) {
        int x0 = 89 + columnIndex * 108;
        int x1 = std::min(x0 + 99, frame.width());
        for (int y = 16; y < 40; y++)
            for (int x = x0; x < x1; x++)
                if (packRgb(frame[{x, y}]) == nameColor)
                    return true;
        return false;
    };

    EXPECT_TRUE(columnHasName(0)) << "column 0 (the real, only party member) has no name text drawn - "
                                      "the classifier or the draw loop is broken.";
    for (int i = 1; i < 5; i++) {
        EXPECT_FALSE(columnHasName(i))
            << "column " << i << " shows name-colored text, but the party only has "
            << pParty->activeCharacterCount() << " member(s) - the MM7 fixed-4-slot roster bug regressed.";
    }
}

// The real MM8 Close button must actually be clickable (not just
// visible), and Esc must still work as an independent path to the same result.
GAME_TEST(MM8, QuickReferenceCloseButtonAndEscapeWork) {
    REQUIRE_MM8();

    auto openQuickReference = [&] {
        ASSERT_EQ(current_screen_type, SCREEN_GAME);
        ASSERT_NE(pBtn_QuickReference, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, pBtn_QuickReference->rect.center().x, pBtn_QuickReference->rect.center().y);
        game.tick(2);
        ASSERT_EQ(current_screen_type, SCREEN_QUICK_REFERENCE);
    };

    game.startNewGame();
    game.tick(5);

    openQuickReference();
    ASSERT_NE(pBtn_ExitCancel, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_ExitCancel->rect.center().x, pBtn_ExitCancel->rect.center().y);
    game.tick(2);
    EXPECT_EQ(current_screen_type, SCREEN_GAME) << "clicking the real MM8 Close button did not close the screen.";

    openQuickReference();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    EXPECT_EQ(current_screen_type, SCREEN_GAME) << "Esc did not close the quick-reference screen.";
}

// Every option on the MM8 rest screen must actually work - proven
// through the real hitboxes (clicks against the measured retail rects), not by rendering alone.
// Waits advance the party clock by exactly their duration (Rest() -> _494035_timed_effects adds
// each frame's restTick, and restOneFrame stops at remainingRestTime == 0); Rest & Heal consumes
// foodRequiredToRest rations and auto-closes the screen when done; Exit Rest closes without
// advancing the clock. Encounters are disabled so the heal path is deterministic.
GAME_TEST(MM8, RestScreenOptionsWork) {
    REQUIRE_MM8();

    engine->config->debug.NoActors.setValue(true);

    game.startNewGame();
    game.tick(5);
    neutralizeMm8AmbientHostiles();

    auto clickCenterOf = [&](GUIButton *button) {
        ASSERT_NE(button, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, button->rect.center().x, button->rect.center().y);
    };
    auto openRest = [&] {
        ASSERT_EQ(current_screen_type, SCREEN_GAME);
        clickCenterOf(pBtn_Rest);
        game.tick(2);
        ASSERT_EQ(current_screen_type, SCREEN_REST) << "rest screen did not open via the top-bar tent";
    };
    auto tickUntil = [&](auto &&pred, int maxFrames, const char *what) {
        for (int i = 0; i < maxFrames; i++) {
            if (pred())
                return;
            game.tick(1);
        }
        FAIL() << what << " - condition not reached within " << maxFrames << " frames";
    };

    openRest();

    // --- Waits -----------------------------------------------------------------
    // Poll on elapsed party time, NOT on currentRestType returning to REST_NONE: a wait shorter
    // than one frame's restTick (gameTimer->dt() * 12 * 64 - thousands of ticks even headless)
    // completes inside the first ticked frame, so REST_NONE is true again before the first poll
    // and the loop would exit without ever pumping the click event. The engine guarantees the
    // exact landing: restOneFrame() clamps restTick to remainingRestTime, and the world clock is
    // frozen while the rest screen holds gameTimer paused, so ONLY the wait advances time.
    auto runWait = [&](GUIButton *button, Duration expected, const char *what) {
        ASSERT_NE(button, nullptr);
        Time before = pParty->GetPlayingTime();
        clickCenterOf(button);
        tickUntil([&] { return pParty->GetPlayingTime() - before >= expected; }, 2000, what);
        EXPECT_EQ(pParty->GetPlayingTime() - before, expected) << what << " advanced the clock by the wrong amount";
    };

    // --- Wait 5 Minutes -----------------------------------------------------
    runWait(pButton_RestUI_Wait5Minutes, Duration::fromMinutes(5), "Wait 5 Minutes");
    EXPECT_EQ(current_screen_type, SCREEN_REST) << "a finished wait should keep the screen open";

    // --- Wait One Hour ------------------------------------------------------
    runWait(pButton_RestUI_Wait1Hour, Duration::fromHours(1), "Wait 1 Hour");

    // --- Rest & Heal 8 Hours (same rest session, before the waits cross a day) --------------
    int foodBefore = pParty->GetFood();
    ASSERT_GE(foodBefore, foodRequiredToRest) << "party must start with enough food for the heal path";
    Time t0 = pParty->GetPlayingTime();
    clickCenterOf(pButton_RestUI_Main);
    tickUntil([] { return current_screen_type != SCREEN_REST; }, 4000, "Rest & Heal completion");
    EXPECT_EQ(currentRestType, REST_NONE) << "heal rest left currentRestType set";
    EXPECT_EQ(foodBefore - pParty->GetFood(), foodRequiredToRest) << "Rest & Heal consumed the wrong amount of food";
    EXPECT_EQ(pParty->GetPlayingTime() - t0, Duration::fromHours(8)) << "Rest & Heal advanced the clock by other than 8 hours";
}

// Second session for the day-crossing waits: waiting until dawn crosses a 4h Rest() boundary
// (re-running Actor::InitializeActors()) AND rolls the date past daily-timer hours, so once rest
// closes, missed daily NPC timers can pop a dialogue over the game screen. Keeping those waits in
// their own fresh session keeps every assertion above independent of that.
GAME_TEST(MM8, RestScreenWaitUntilDawnAndExitWork) {
    REQUIRE_MM8();

    engine->config->debug.NoActors.setValue(true);

    game.startNewGame();
    game.tick(5);
    neutralizeMm8AmbientHostiles();

    auto clickCenterOf = [&](GUIButton *button) {
        ASSERT_NE(button, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, button->rect.center().x, button->rect.center().y);
    };
    auto tickUntil = [&](auto &&pred, int maxFrames, const char *what) {
        for (int i = 0; i < maxFrames; i++) {
            if (pred())
                return;
            game.tick(1);
        }
        FAIL() << what << " - condition not reached within " << maxFrames << " frames";
    };

    ASSERT_EQ(current_screen_type, SCREEN_GAME);
    clickCenterOf(pBtn_Rest);
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_REST) << "rest screen did not open via the top-bar tent";

    // --- Wait Until Dawn ----------------------------------------------------
    Duration expectedDawn = timeUntilDawn();
    ASSERT_GT(expectedDawn, 0_ticks);
    Time beforeDawn = pParty->GetPlayingTime();
    clickCenterOf(pButton_RestUI_WaitUntilDawn);
    tickUntil([&] { return pParty->GetPlayingTime() - beforeDawn >= expectedDawn; }, 4000, "Wait Until Dawn");
    EXPECT_EQ(pParty->GetPlayingTime() - beforeDawn, expectedDawn) << "Wait Until Dawn did not land on dawn";

    // --- Exit Rest ----------------------------------------------------------
    Time t0 = pParty->GetPlayingTime();
    clickCenterOf(pButton_RestUI_Exit);
    game.tick(2);
    EXPECT_NE(current_screen_type, SCREEN_REST) << "Exit Rest did not close the screen";
    EXPECT_EQ(pParty->GetPlayingTime(), t0) << "Exit Rest advanced the clock";
}

// ============================================================================
// The spellbook rendered black with only a Close plaque.
// Real assets found via a fuller LodTool census (this ticket's own commit message has the full
// table): "stxtu"/"stxtd" (close), "gf-aspell"/"gf-aspelld" (Quick Spell arm/disarm, in the
// "00 add.icons.lod" patch archive), "st{suffix}d"/"st{suffix}u" (9 school tab medallions).
// The page pictures are "sb{letters}000" in EnglishD.lod, found later.
// ============================================================================

// Grants the caster (pCharacters[0] - MM8 is solo, and a successful cast's own
// SetRecoveryTime can switch pParty->activeCharacter() away to an unrecruited placeholder slot,
// so the caster's identity must be pinned by index, not re-read via activeCharacter() after a
// cast) a single, cheap-to-cast known spell (SPELL_FIRE_TORCH_LIGHT, 1 mana at every mastery -
// Spells.cpp's own SpellData table) plus enough Fire skill for its tab to show, same recipe as
// GameTests_ScenarioReplay.cpp's execSetupLearnSpell.
void grantTorchLight(int mana) {
    Character &character = pParty->pCharacters[0];
    character.bHaveSpell[SPELL_FIRE_TORCH_LIGHT] = true;
    character.pActiveSkills[SKILL_FIRE] = CombinedSkillValue(1, pSpellDatas[SPELL_FIRE_TORCH_LIGHT].skillMastery);
    character.mana = mana;
}

GUIButton *findScreenButton(std::string_view id) {
    if (pGUIWindow_CurrentMenu == nullptr)
        return nullptr;
    for (GUIButton *button : pGUIWindow_CurrentMenu->vButtons)
        if (button->id == id)
            return button;
    return nullptr;
}

GAME_TEST(MM8, SpellbookRendersRealMm8Assets) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    grantTorchLight(5);

    ASSERT_NE(pBtn_Skull, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_Skull->rect.center().x, pBtn_Skull->rect.center().y);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_SPELL_BOOK);

    ASSERT_NE(pBtn_CloseBook, nullptr);
    EXPECT_EQ(pBtn_CloseBook->rect.topLeft(), Pointi(0, 409))
        << "Close should sit at MM8's real measured position, not MM7's {561,450}.";
    ASSERT_NE(pBtn_InstallRemoveSpell, nullptr);
    EXPECT_EQ(pBtn_InstallRemoveSpell->rect.topLeft(), Pointi(0, 320));

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    // Parchment of the page picture - proves the screen is not bare black.
    Color pageColor = frame[{200, 250}];
    EXPECT_NEAR(pageColor.r, 228, 30);
    EXPECT_NEAR(pageColor.g, 200, 30);
    EXPECT_NEAR(pageColor.b, 135, 30);
    EXPECT_GT(pageColor.r, pageColor.b) << "page fill should read warm/tan, not a flat placeholder colour.";

    // Real spell-icon art for the known Torch Light spell (button id "SpellBook_Spell0" - see
    // spellIndexInMagicSchool(SPELL_FIRE_TORCH_LIGHT) == 0).
    GUIButton *spellButton = findScreenButton("SpellBook_Spell0");
    ASSERT_NE(spellButton, nullptr) << "known Fire spell should have a clickable icon on its own page.";

    std::error_code dumpEc;
    std::filesystem::create_directories("test/output/jaj2377", dumpEc);
    Blob png = png::encode(frame);
    std::ofstream f("test/output/jaj2377/spellbook.png", std::ios::binary);
    f.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
}

// AC: "selecting a known spell casts it (or arms it)" - the real 2-click flow (UIMSG_SelectSpell
// in Game.cpp): first click on a known spell's icon only selects/arms it (book stays open, no
// mana spent); a second click on the same, already-selected icon casts it for real (book closes
// back to exploration, mana drops by the spell's real cost).
GAME_TEST(MM8, SpellbookCastsSelectedSpellOnSecondClick) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    grantTorchLight(5);

    ASSERT_NE(pBtn_Skull, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_Skull->rect.center().x, pBtn_Skull->rect.center().y);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_SPELL_BOOK);

    GUIButton *spellButton = findScreenButton("SpellBook_Spell0");
    ASSERT_NE(spellButton, nullptr);
    int manaBeforeArm = pParty->pCharacters[0].mana;

    game.pressAndReleaseButton(BUTTON_LEFT, spellButton->rect.center().x, spellButton->rect.center().y);
    game.tick(2);
    EXPECT_EQ(current_screen_type, SCREEN_SPELL_BOOK) << "arming a spell (1st click) must not close the book.";
    EXPECT_EQ(pParty->pCharacters[0].mana, manaBeforeArm) << "arming a spell must not spend mana.";

    game.pressAndReleaseButton(BUTTON_LEFT, spellButton->rect.center().x, spellButton->rect.center().y);
    // The book pauses gameTimer while open (GUIWindow_Spellbook's own ctor) and passive mana
    // regen resumes with the game clock once it closes - tick only until the screen actually
    // flips, not a fixed count, so the mana snapshot isn't diluted by extra post-cast regen frames.
    for (int i = 0; i < 3 && current_screen_type != SCREEN_GAME; i++)
        game.tick(1);
    EXPECT_EQ(current_screen_type, SCREEN_GAME) << "casting an armed known spell (2nd click) should close the book.";
    // The book closes on the SAME tick as the 2nd click (Game.cpp's UIMSG_SelectSpell handler),
    // but the actual cast is deferred one frame further (addMessageNextFrame(UIMSG_CastSpellFromBook))
    // and only takes effect once CastSpellInfoHelpers::castSpell() processes the queued spell on a
    // later tick - same "tick(2) to unblock the queued spell" idiom EngineController.cpp already
    // uses for targeted casts. Do this instead of widening the loop above, which would exit early
    // as soon as the screen flips and never reach the tick where mana is actually spent.
    game.tick(2);
    // A successful cast's SetRecoveryTime switches pParty->activeCharacter() away to an
    // unrecruited placeholder slot - read the caster back by its pinned index (pCharacters[0]),
    // not activeCharacter(), or this reads a different character's (nearly full) mana instead.
    EXPECT_EQ(manaBeforeArm - pParty->pCharacters[0].mana, 1) << "Torch Light should cost exactly 1 mana.";
}

// AC: "a spell the character cannot cast is refused the way the original refuses it" - same 2-click
// flow, but with 0 mana: CastSpellInfo.cpp's own CanCastSpell() gate refuses it (real production
// logic, not special-cased for this test) and reports LSTR_NOT_ENOUGH_SPELL_POINTS on the status
// bar - mana is left untouched either way.
GAME_TEST(MM8, SpellbookRefusesCastWithoutEnoughMana) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    grantTorchLight(0);

    ASSERT_NE(pBtn_Skull, nullptr);
    game.pressAndReleaseButton(BUTTON_LEFT, pBtn_Skull->rect.center().x, pBtn_Skull->rect.center().y);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_SPELL_BOOK);

    GUIButton *spellButton = findScreenButton("SpellBook_Spell0");
    ASSERT_NE(spellButton, nullptr);

    game.pressAndReleaseButton(BUTTON_LEFT, spellButton->rect.center().x, spellButton->rect.center().y);
    game.tick(2);
    game.pressAndReleaseButton(BUTTON_LEFT, spellButton->rect.center().x, spellButton->rect.center().y);
    for (int i = 0; i < 3 && current_screen_type != SCREEN_GAME; i++)
        game.tick(1);
    // See SpellbookCastsSelectedSpellOnSecondClick: the refusal itself is decided inside
    // CastSpellInfoHelpers::castSpell(), which only runs one frame after the screen has already
    // closed - tick(2) to reach it before asserting.
    game.tick(2);

    EXPECT_EQ(pParty->pCharacters[0].mana, 0) << "a refused cast must not spend mana.";
    EXPECT_EQ(engine->_statusBar->get(), localization->str(LSTR_NOT_ENOUGH_SPELL_POINTS))
        << "the original's own refusal message should show, not a silent failure.";
}

// Casting a Body spell after a Spirit spell was refused as overlapping the Spirit page's own spell icons, so every school tab
// must be pressable from whichever page is open: Spirit, Body, Mind, Body, Spirit.
GAME_TEST(MM8, SpellbookSchoolSwitchCastsFromEveryPage) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    Character &caster = pParty->pCharacters[0];
    for (MagicSchool school : {MAGIC_SCHOOL_SPIRIT, MAGIC_SCHOOL_BODY, MAGIC_SCHOOL_MIND}) {
        caster.pActiveSkills[skillForMagicSchool(school)] = CombinedSkillValue(1, MASTERY_MASTER);
        for (SpellId spell : spellsForMagicSchool(school))
            caster.bHaveSpell[spell] = true;
    }
    caster.mana = 1000;

    const std::array<std::pair<MagicSchool, SpellId>, 5> casts = {{
        {MAGIC_SCHOOL_SPIRIT, SPELL_SPIRIT_BLESS},
        {MAGIC_SCHOOL_BODY, SPELL_BODY_FIRST_AID},
        {MAGIC_SCHOOL_MIND, SPELL_MIND_CURE_PARALYSIS},
        {MAGIC_SCHOOL_BODY, SPELL_BODY_FIRST_AID},
        {MAGIC_SCHOOL_SPIRIT, SPELL_SPIRIT_BLESS},
    }};
    for (const auto &[school, spell] : casts) {
        caster.timeToRecovery = 0_ticks;
        const int manaBefore = caster.mana;
        game.castSpell(1, spell, nullptr, ITEM_NULL, 0);
        EXPECT_EQ(caster.lastOpenedSpellbookPage, school) << "the book must end on the school of the spell just cast.";
        EXPECT_LT(caster.mana, manaBefore) << magic_enum::enum_name(spell) << " must spend mana.";
    }
}

// ============================================================================
// Real MM8 tab-button art + row-connector fill for the
// character-record screen, replacing the black band that was left as a
// deferred follow-up.
// ============================================================================

// Proves the census in UICharacter.cpp's constructor comment: every "but2Xu/d/h" asset actually
// resolves to real MM8 art, not `LodTextureCache`'s 53x52 "pending" placeholder glyph
// (a `GraphicsImage` keeps the name it was asked for even after falling
// back to the placeholder, so checking the resolved SIZE is the reliable signal, not the name).
GAME_TEST(MM8, CharacterRecordTabButtonsResolveRealMm8Assets) {
    REQUIRE_MM8();

    static constexpr std::array<const char *, 5> kPrefixes = {"but20", "but21", "but22", "but23", "but24"};
    static constexpr std::array<const char *, 3> kSuffixes = {"u", "d", "h"};
    constexpr Sizei kPendingPlaceholderSize = {53, 52};
    constexpr Sizei kExpectedSize = {75, 26};

    int checked = 0;
    for (const char *prefix : kPrefixes) {
        for (const char *suffix : kSuffixes) {
            std::string name = std::string(prefix) + suffix;
            std::shared_ptr<GraphicsImage> tex = assets->getImage_ColorKeyFromEnglishDLOD(name);
            ASSERT_NE(tex, nullptr) << name << " failed to load at all - EnglishD.lod missing?";
            EXPECT_NE(tex->size(), kPendingPlaceholderSize)
                << name << " resolved to the 'pending' placeholder glyph, not real art.";
            EXPECT_EQ(tex->size(), kExpectedSize)
                << name << " isn't the expected 75x26 tab-button plate size.";
            checked++;
        }
    }
    EXPECT_EQ(checked, 15);
}

// Proves real pixels, not just that the assets above resolve: the ~16px gaps between the 5 tab
// buttons plus the buttons' own footprint (x=8..465, y=340..365) must no longer render solid
// black. RED without the fix (measured on this exact commit before it landed: 41% of this exact
// region was (0,0,0), via a throwaway diagnostic capture) - GREEN once the row-connector `FillRect`
// and the real button art (both in `GUIWindow_CharacterRecord::Update()`) are in place.
GAME_TEST(MM8, CharacterRecordTabRowHasNoBlackBand) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_CHARACTERS);

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_EQ(frame.width(), 640);
    ASSERT_EQ(frame.height(), 480);
    ASSERT_TRUE(assertFrameNotBlank(frame));

    int blackPixels = 0, total = 0;
    for (int y = 340; y < 365; y++) {
        for (int x = 8; x < 465; x++) {
            total++;
            Color c = frame[{x, y}];
            if (c.r < 4 && c.g < 4 && c.b < 4)
                blackPixels++;
        }
    }
    EXPECT_LT(blackPixels, total / 20)
        << blackPixels << "/" << total << " near-black pixels in the tab-button row - the black "
           "band between the inventory grid and the party panel is back.";
}

// `CharacterUI_SkillsTab_Draw`'s title used MM7's `{24, 18}` unconditionally - measured
// via a cell measurement against the real MM8 `fr_skill` background and
// confirmed by real-GL capture: `drawSkillTable`'s font switch (pFontArrus -> pFontLucida for the
// first skill row) flushes the still-queued title glyphs and blanks their top when the title sits
// above y=25 on this window, leaving only descenders visible right above the divider - matching
// the founder's "заголовок наполовину срезан сверху" report exactly. RED on the old `{24, 18}`
// (measured on this exact commit before the fix: title ink pixel count in its own cell drops to
// ~190-370, well under a real glyph's ~500+) - GREEN with `kMm8SkillsTitlePos` ({24, 25}). Both
// outputs are in this ticket's Linear comment.
// `CharacterUI_StatsTab_Draw`'s own title is included here too as a regression guard: it never
// switches fonts mid-draw and was already correct (see its own comment in UICharacter.cpp), so
// this half of the test stays green throughout - it isn't the RED/GREEN half of the DoD check.
GAME_TEST(MM8, CharacterRecordStatsSkillsTitleInsideFrame) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.goToInventory(0);
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_CHARACTERS);

    // Bright/near-white text-pixel count within a rect - a full glyph's cap-height clears several
    // hundred; a top-clipped glyph (only descenders visible) clears well under half that (measured
    // 191-370 broken vs 490-590 fixed - see the comment above).
    auto countBrightPixels = [](const RgbaImage &frame, Recti rect) {
        int count = 0;
        for (int y = rect.y; y < rect.y + rect.h; y++) {
            for (int x = rect.x; x < rect.x + rect.w; x++) {
                Color c = frame[{x, y}];
                if ((c.r + c.g + c.b) / 3 > 140)
                    count++;
            }
        }
        return count;
    };
    // Title cell measured off fr_stats.png/fr_skill.png:
    // local y 0-29/30 -> screen y 8-38 at the background quad's {8, 8} draw position. y starts at
    // 19 (not 8) to exclude the always-bright coin/food HUD icon row above the title.
    constexpr Recti kTitleCell = {16, 19, 444, 26};
    constexpr int kMinTitleInk = 400;

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickStatsBtn, 0, 0);
    game.tick(5);
    RgbaImage statsFrame;
    game.runGameRoutine([&] { statsFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(statsFrame));
    int statsInk = countBrightPixels(statsFrame, kTitleCell);
    EXPECT_GT(statsInk, kMinTitleInk) << "Stats title looks clipped/blanked (ink=" << statsInk
                                       << ") - regression in a tab that was already correct.";

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickSkillsBtn, 0, 0);
    game.tick(5);
    RgbaImage skillsFrame;
    game.runGameRoutine([&] { skillsFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(skillsFrame));
    int skillsInk = countBrightPixels(skillsFrame, kTitleCell);
    EXPECT_GT(skillsInk, kMinTitleInk) << "Skills title looks clipped/blanked (ink=" << skillsInk
                                        << ") - the top-of-glyph blanking is back.";
}

// `con_x` (the MM7 scroll-thumb marker) doesn't exist under any name in MM8's data (full
// census of icons.lod/icons.UI.lod/EnglishD.lod/EnglishT.lod/bitmaps.lod/sprites.lod/games.lod/
// new.lod -
// and resolved to the engine's "pending" placeholder glyph - the teal/red plaque the founder saw.
// RED on `con_x` used unconditionally (reproduced pre-fix: `getImage_ColorKey("con_x")` measures
// exactly the placeholder's 53x52 size) - GREEN with `bt_slide` (a real, differently-styled MM8
// scroll-thumb marker). The up/down arrow icons (`ar_up_up`/`ar_dn_up`/etc.) are included as a
// regression guard only: the LOD census found real, correctly-decoding MM8 art under those exact
// MM7 names already (no placeholder, no rename needed) - this half of the test stays green
// throughout, it isn't the RED/GREEN half of the DoD check.
GAME_TEST(MM8, CharacterRecordAwardsScrollAssetsResolveRealArt) {
    REQUIRE_MM8();

    constexpr Sizei kPendingPlaceholderSize = {53, 52};

    std::shared_ptr<GraphicsImage> slide = assets->getImage_ColorKey("bt_slide");
    ASSERT_NE(slide, nullptr) << "bt_slide failed to load at all - icons.lod missing?";
    EXPECT_NE(slide->size(), kPendingPlaceholderSize)
        << "bt_slide resolved to the 'pending' placeholder glyph, not real art.";

    for (const char *name : {"ar_up_up", "ar_up_dn", "ar_dn_up", "ar_dn_dn"}) {
        std::shared_ptr<GraphicsImage> tex = assets->getImage_Solid(name);
        ASSERT_NE(tex, nullptr) << name << " failed to load at all - icons.lod missing?";
        EXPECT_NE(tex->size(), kPendingPlaceholderSize)
            << name << " resolved to the 'pending' placeholder glyph, not real art.";
    }
}

// Proves the Awards tab's up/down arrows and scroll-thumb click handlers actually MOVE
// the list, not just that `createAwardsScrollBar()` registers a clickable rect with a texture -
// `CharacterUI_AwardsTab_Draw` had no per-frame draw call for either arrow at all before this
// ticket (only a momentary click-flash, same class as the already fixed tab row), so a
// render-only check wouldn't have caught a hitbox drawn in the wrong place. Grants every award
// with real text (derived from `allAwards()`/`AwardTable`, not a hardcoded count) so the list
// overflows the visible MM8 window regardless of how many awards a given data set ships.
GAME_TEST(MM8, CharacterRecordAwardsTabScrollingMovesTheList) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    for (AwardId award : allAwards())
        pParty->activeCharacter()._achievedAwardsBits.set(award);

    game.goToInventory(0);
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_CHARACTERS);

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickAwardsBtn, 0, 0);
    game.tick(5);

    auto *characterRecord = dynamic_cast<GUIWindow_CharacterRecord *>(pGUIWindow_CurrentMenu.get());
    ASSERT_NE(characterRecord, nullptr);
    ASSERT_EQ(characterRecord->startAwardElem(), 0);
    ASSERT_GT(characterRecord->scrollableAwardSteps(), 0)
        << "Granting every award didn't overflow the visible window - can't exercise scrolling.";

    // Hitbox-matches-drawing check: `createAwardsScrollBar()` only ever registered a clickable
    // rect - nothing drew the up/down arrows there every frame before this ticket. Both
    // arrow icons (`ar_up_up.png`/`ar_dn_up.png`) have a solid black glyph core dead center
    // (measured directly off the decoded asset); the marble background never hits pure black there
    // (measured min channel ~32-36 at the same spot using the old MM7-literal rect, pre-fix) - a
    // near-black center pixel is a reliable, cheap signal that a real icon is actually drawn at
    // this exact rect, not just registered as a click target. RED pre-fix (background marble
    // texture, not black); GREEN post-fix (the arrow icon's own black core).
    ASSERT_NE(pBtn_Up, nullptr);
    ASSERT_NE(pBtn_Down, nullptr);
    auto isNearBlack = [](const RgbaImage &frame, Recti rect) {
        Color c = frame[{rect.x + rect.w / 2, rect.y + rect.h / 2}];
        return c.r < 15 && c.g < 15 && c.b < 15;
    };
    RgbaImage arrowsFrame;
    game.runGameRoutine([&] { arrowsFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(arrowsFrame));
    EXPECT_TRUE(isNearBlack(arrowsFrame, pBtn_Up->rect))
        << "pBtn_Up's own hitbox (" << pBtn_Up->rect.w << "x" << pBtn_Up->rect.h << " @ " << pBtn_Up->rect.x
        << "," << pBtn_Up->rect.y << ") has no visible arrow icon drawn in it.";
    EXPECT_TRUE(isNearBlack(arrowsFrame, pBtn_Down->rect))
        << "pBtn_Down's own hitbox has no visible arrow icon drawn in it.";

    // Content-list rect only (excludes the moving thumb/arrows, which change in a way this test
    // already checks separately via startAwardElem() - keeps this diff a pure "did the award TEXT
    // move" signal).
    constexpr Recti kListRect = {20, 56, 400, 240};
    auto countDifferentPixels = [](const RgbaImage &a, const RgbaImage &b, Recti rect) {
        int diff = 0;
        for (int y = rect.y; y < rect.y + rect.h; y++)
            for (int x = rect.x; x < rect.x + rect.w; x++)
                if (a[{x, y}] != b[{x, y}])
                    diff++;
        return diff;
    };

    RgbaImage topFrame;
    game.runGameRoutine([&] { topFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(topFrame));

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickAwardsDownBtn, 0, 0);
    game.tick(5);
    EXPECT_EQ(characterRecord->startAwardElem(), 1) << "Down-arrow click didn't advance the list.";

    RgbaImage afterDownFrame;
    game.runGameRoutine([&] { afterDownFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(afterDownFrame));
    EXPECT_GT(countDifferentPixels(topFrame, afterDownFrame, kListRect), 50)
        << "Awards list didn't visibly move after a down-arrow click.";

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickAwardsUpBtn, 0, 0);
    game.tick(5);
    EXPECT_EQ(characterRecord->startAwardElem(), 0) << "Up-arrow click didn't move the list back.";

    RgbaImage backAtTopFrame;
    game.runGameRoutine([&] { backAtTopFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(backAtTopFrame));
    EXPECT_LT(countDifferentPixels(topFrame, backAtTopFrame, kListRect), 20)
        << "Up-arrow click didn't restore the original list frame.";

    // Click the middle of the scroll track - `clickAwardsScroll` reads the real mouse position
    // (not a message param), so the mouse has to actually be there first.
    ASSERT_NE(pBtn_Scroll, nullptr);
    Pointi midClick = {pBtn_Scroll->rect.x + pBtn_Scroll->rect.w / 2, pBtn_Scroll->rect.y + pBtn_Scroll->rect.h / 2};
    mouse->setPosition(midClick);
    engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickAwardScrollBar, 0, 0);
    game.tick(5);
    // `segmentHeight = rect.h / _scrollableAwardSteps` (integer division in `clickAwardsScroll`)
    // means a middle click doesn't land pixel-exactly on steps/2 - checking it lands in the middle
    // HALF of the range (not near either edge) is what the acceptance criteria actually cares
    // about, without being fragile to that rounding.
    int steps = characterRecord->scrollableAwardSteps();
    int landed = characterRecord->startAwardElem();
    EXPECT_GT(landed, steps / 4) << "Middle-of-track click landed too close to the top (steps=" << steps << ").";
    EXPECT_LT(landed, steps - steps / 4) << "Middle-of-track click landed too close to the bottom (steps=" << steps << ").";

    RgbaImage midFrame;
    game.runGameRoutine([&] { midFrame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(midFrame));
    EXPECT_GT(countDifferentPixels(topFrame, midFrame, kListRect), 50)
        << "Awards list didn't visibly move after a middle-of-track scrollbar click.";
}

// The data layer for MM8 recruitment - `roster.txt` (MM8's table of
// recruitable companions) parsed into `rosterMm8` (`Engine/Tables/RosterTable.h`), and
// `characterFromRosterRow()` builds a party-ready `Character` from a row (name, race/class,
// portrait, level, stats, skills -/ the KB docs for the column schema and
// the `Character::rosterId` field design this ticket implements). This ticket adds nothing to the
// party (F3's job) - it only proves the builder itself works for both companions the epic cares
// about, Overdune Snapfinger (row 4) and Dyson Leyland (row 34).
GAME_TEST(MM8, RosterBuild) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    ASSERT_GT(rosterMm8.size(), 34u) << "roster.txt should have parsed at least 35 rows (0..34).";
    ASSERT_EQ(rosterMm8[4].name, "Overdune Snapfinger");
    ASSERT_EQ(rosterMm8[34].name, "Dyson Leyland");

    for (int rosterId : {4, 34}) {
        Character character = characterFromRosterRow(rosterId);
        EXPECT_EQ(character.rosterId, rosterId);
        std::string portraitName = fmt::format("pc{:02}-01", character.uCurrentFace + 1);
        bool portraitLoadable = pIcons_LOD->exists(portraitName);
        MM_INFO("[RosterBuild] id={} name='{}' class='{}' face={} level={} portrait={} portrait_loadable={}",
                     rosterId, character.name, mm8RaceName(character.GetRace()), character.uCurrentFace,
                     character.uLevel, portraitName, portraitLoadable);
        EXPECT_TRUE(portraitLoadable) << "roster id " << rosterId << "'s portrait '" << portraitName
                                       << "' should resolve to a real icons.lod texture.";
    }
}

// A level 50 hero joined with no experience at all and could not train for level 51 even after hours in the party.
GAME_TEST(MM8, RosterExperience) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    constexpr int kCauri = 30;
    ASSERT_EQ(rosterMm8[kCauri].name, "Cauri Blackthorne");
    ASSERT_EQ(rosterMm8[kCauri].level, 50);
    ASSERT_EQ(rosterMm8[1].name, "Devlin Arcanus");

    ASSERT_TRUE(pParty->activateFromInn(1));
    ASSERT_TRUE(pParty->recruitRoster(kCauri));
    Character &devlin = pParty->pCharacters[pParty->activeCharacterCount() - 2];
    Character &cauri = pParty->pCharacters[pParty->activeCharacterCount() - 1];
    ASSERT_EQ(devlin.rosterId, 1);
    ASSERT_EQ(cauri.rosterId, kCauri);

    EXPECT_EQ(devlin.experience, static_cast<uint64_t>(rosterMm8[1].experience));
    EXPECT_GT(devlin.experience, 0u);
    EXPECT_EQ(cauri.experience, static_cast<uint64_t>(rosterMm8[kCauri].experience));
    EXPECT_FALSE(cauri.CanTrainToNextLevel());
    cauri.experience += 50000;
    EXPECT_TRUE(cauri.CanTrainToNextLevel());
}

// The party-side half of party-capacity - `Party::recruitRoster`/
// `dismissRoster`/`isRosterInParty`/`activeCharacterCount()` (design the KB doc:
// grow `pCharacters` to 5, repurpose `PartyMM8Roster` to the Adventurer's Inn bench). Proves a fresh
// MM8 party can grow from the solo champion to the retail cap of 5, that a 6th recruit overflows to
// the Inn instead, and that dismissing a member sends them there too. The HUD-portrait half of this
// ticket's AC (per-slot portrait texture name resolves for every active slot) is checked the same
// way `RosterBuild` above checks it - independent of the live `game_ui_player_faces` HUD cache, not
// by driving the actual draw call (UI layout/positioning for a >1-member MM8 party is a separate concern).
GAME_TEST(MM8, PartyRecruit) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    auto logStep = [](std::string_view step) {
        MM_INFO("[PartyRecruit] {} activeCharacterCount={} innCount={}", step,
                     pParty->activeCharacterCount(), pParty->mm8Roster.innCount());
    };

    ASSERT_EQ(pParty->activeCharacterCount(), 1) << "A fresh MM8 game should start as a solo champion.";
    logStep("new game");

    ASSERT_TRUE(pParty->recruitRoster(4));
    EXPECT_EQ(pParty->activeCharacterCount(), 2);
    EXPECT_TRUE(pParty->isRosterInParty(4));
    EXPECT_EQ(pParty->pCharacters[1].name, "Overdune Snapfinger");
    logStep("recruitRoster(4)");

    ASSERT_TRUE(pParty->recruitRoster(34));
    EXPECT_EQ(pParty->activeCharacterCount(), 3);
    EXPECT_TRUE(pParty->isRosterInParty(34));
    logStep("recruitRoster(34)");

    // 2 more (not 3) fill the party to the cap: champion + {4, 34} already = 3, + these 2 = 5.
    // Roster 1 waits on the Inn bench from a new game, so it joins by activation.
    ASSERT_TRUE(pParty->activateFromInn(1)) << "roster id 1";
    logStep("activateFromInn(1)");
    ASSERT_TRUE(pParty->recruitRoster(2)) << "roster id 2";
    logStep("recruitRoster(2)");
    ASSERT_EQ(pParty->activeCharacterCount(), 5) << "Champion + 4 recruits is retail MM8's active party cap.";

    constexpr int kSixthRosterId = 3;
    ASSERT_FALSE(pParty->recruitRoster(kSixthRosterId)) << "A full party's 6th recruit should overflow to the Inn.";
    EXPECT_EQ(pParty->activeCharacterCount(), 5) << "The active party shouldn't grow past 5.";
    EXPECT_FALSE(pParty->isRosterInParty(kSixthRosterId));
    EXPECT_TRUE(pParty->mm8Roster.isInInn(kSixthRosterId));
    logStep(fmt::format("recruitRoster({}) overflow", kSixthRosterId));

    ASSERT_TRUE(pParty->dismissRoster(4));
    EXPECT_EQ(pParty->activeCharacterCount(), 4);
    EXPECT_FALSE(pParty->isRosterInParty(4));
    EXPECT_TRUE(pParty->mm8Roster.isInInn(4));
    logStep("dismissRoster(4)");

    // HUD party bar portrait check (per-slot texture name resolves for every active slot).
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        std::string portraitName = fmt::format("pc{:02}-01", pParty->pCharacters[i].uCurrentFace + 1);
        bool portraitLoadable = pIcons_LOD->exists(portraitName);
        MM_INFO("[PartyRecruit] slot={} name='{}' portrait={} portrait_loadable={}",
                     i, pParty->pCharacters[i].name, portraitName, portraitLoadable);
        EXPECT_TRUE(portraitLoadable) << "party slot " << i << "'s portrait '" << portraitName
                                       << "' should resolve to a real icons.lod texture.";
    }
}

// The Adventurer's Inn engine ops - `Party::activateFromInn()`
// (bench -> party) and `Party::swapWithInn()` (bench <-> party, atomic so it works with a full
// party) - plus the retail rules the screen-29 UI (I2, held behind this ticket) will need to
// enforce: the champion (slot 0, `rosterId == 0`) can never be benched or swapped out via the Inn,
// and a dismiss/bench is refused while `bTurnBasedModeOn` (retail's `global.txt` row 740 - see
// the KB doc for where that string was found).
GAME_TEST(MM8, PartyInnOps) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    auto logCase = [](std::string_view caseName, bool ok) {
        MM_INFO("[InnOps] case={} ok={} active={} inn={}", caseName, ok ? 1 : 0,
                     pParty->activeCharacterCount(), pParty->mm8Roster.innCount());
    };

    // Fill the party to the retail cap of 5 (champion + 4), then a 5th recruit (id 3) overflows to
    // the Inn bench - gives us a bench member to activate/swap below. Elsbeth (7) also waits on the bench from a new game.
    ASSERT_TRUE(pParty->recruitRoster(4));
    ASSERT_TRUE(pParty->recruitRoster(34));
    ASSERT_TRUE(pParty->activateFromInn(1));
    ASSERT_TRUE(pParty->recruitRoster(2));
    ASSERT_EQ(pParty->activeCharacterCount(), 5);
    ASSERT_FALSE(pParty->recruitRoster(3)) << "a full party's 5th recruit should overflow to the Inn.";
    ASSERT_TRUE(pParty->mm8Roster.isInInn(3));
    ASSERT_EQ(pParty->mm8Roster.innCount(), 2); // {7, 3}

    // case=activate_full: party is already full (5) - activating the bench member is refused.
    {
        bool ok = pParty->activateFromInn(3);
        EXPECT_FALSE(ok);
        EXPECT_EQ(pParty->activeCharacterCount(), 5);
        EXPECT_EQ(pParty->mm8Roster.innCount(), 2);
        EXPECT_TRUE(pParty->mm8Roster.isInInn(3)) << "activate_full must change nothing.";
        logCase("activate_full", ok);
    }

    // Free a slot so `activate` below has room (turn-based mode is off, so this itself succeeds).
    ASSERT_TRUE(pParty->dismissRoster(4));
    ASSERT_EQ(pParty->activeCharacterCount(), 4);
    ASSERT_EQ(pParty->mm8Roster.innCount(), 3); // {7, 3, 4}

    // case=activate: bench -> party, with fewer than 5 active.
    {
        bool ok = pParty->activateFromInn(4);
        EXPECT_TRUE(ok);
        EXPECT_EQ(pParty->activeCharacterCount(), 5);
        EXPECT_EQ(pParty->mm8Roster.innCount(), 2); // {7, 3}
        EXPECT_TRUE(pParty->isRosterInParty(4));
        EXPECT_FALSE(pParty->mm8Roster.isInInn(4));
        logCase("activate", ok);
    }

    // case=swap: full party (5) - swap bench companion 3 with active companion 34.
    {
        bool ok = pParty->swapWithInn(3, 34);
        EXPECT_TRUE(ok);
        EXPECT_EQ(pParty->activeCharacterCount(), 5) << "swap must not change how many are active.";
        EXPECT_EQ(pParty->mm8Roster.innCount(), 2); // {7, 34}
        EXPECT_TRUE(pParty->isRosterInParty(3));
        EXPECT_FALSE(pParty->mm8Roster.isInInn(3));
        EXPECT_TRUE(pParty->mm8Roster.isInInn(34));
        EXPECT_FALSE(pParty->isRosterInParty(34));
        logCase("swap", ok);
    }

    // case=swap_champion: swapping the champion (rosterId == 0) out via the Inn is refused.
    {
        bool ok = pParty->swapWithInn(34, 0);
        EXPECT_FALSE(ok);
        EXPECT_EQ(pParty->activeCharacterCount(), 5);
        EXPECT_EQ(pParty->mm8Roster.innCount(), 2);
        EXPECT_TRUE(pParty->mm8Roster.isInInn(34)) << "swap_champion must change nothing.";
        logCase("swap_champion", ok);
    }

    // case=bench_champion: dismissing/benching the champion (rosterId == 0) is refused.
    {
        bool ok = pParty->dismissRoster(0);
        EXPECT_FALSE(ok);
        EXPECT_EQ(pParty->activeCharacterCount(), 5);
        EXPECT_EQ(pParty->mm8Roster.innCount(), 2) << "bench_champion must change nothing.";
        logCase("bench_champion", ok);
    }

    // case=dismiss_turnbased: dismiss is refused while `bTurnBasedModeOn`, status bar shows the
    // real retail `global.txt` row 740.
    {
        pParty->bTurnBasedModeOn = true;
        bool ok = pParty->dismissRoster(3);
        pParty->bTurnBasedModeOn = false;
        EXPECT_FALSE(ok);
        EXPECT_EQ(pParty->activeCharacterCount(), 5);
        EXPECT_EQ(pParty->mm8Roster.innCount(), 2) << "dismiss_turnbased must change nothing.";
        EXPECT_TRUE(pParty->isRosterInParty(3));
        EXPECT_EQ(engine->_statusBar->lastEvent(),
                  localization->str(LSTR_YOU_CANNOT_DISMISS_A_CHARACTER_IN_TURN_BASED_MODE))
            << "a refused dismiss must show retail's global.txt 740 status text.";
        logCase("dismiss_turnbased", ok);
    }
}

// AC1/AC2. the measurement (`active_before=5
// active_after=1 inn_before=1 inn_after=0 in_party_34_after=0`) found that a fork save/load lost
// every non-champion party member, the Inn bench, and both `isRosterInParty` reads. The fix is
// `MM8PartyExtra_MM7` (`mm8party.bin`, `CompositeSnapshots.{h,cpp}`): an optional extra LOD entry
// carrying the 5th active slot, every slot's `rosterId`, and the Inn bench, read only if present so
// MM7 project data `.dod` files/older fork saves keep reconstructing exactly as before. This test now
// asserts the round trip instead of just recording it, and that the Inn ops still work on the
// state a save/load just rebuilt.
GAME_TEST(MM8, PartyInnSaveLoad) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    ASSERT_TRUE(pParty->recruitRoster(4));
    ASSERT_TRUE(pParty->recruitRoster(34));
    ASSERT_TRUE(pParty->activateFromInn(1)); // Devlin waits on the bench from a new game.
    ASSERT_TRUE(pParty->recruitRoster(2));
    ASSERT_EQ(pParty->activeCharacterCount(), 5);
    ASSERT_FALSE(pParty->recruitRoster(3)) << "a full party's 5th recruit should overflow to the Inn.";
    ASSERT_TRUE(pParty->mm8Roster.isInInn(3));
    ASSERT_TRUE(pParty->isRosterInParty(34));
    ASSERT_TRUE(pParty->isRosterInParty(4));

    int activeBefore = pParty->activeCharacterCount();
    int benchBefore = pParty->mm8Roster.innCount();

    Blob saved = game.saveGame();
    game.loadGame(saved);

    int activeAfter = pParty->activeCharacterCount();
    int benchAfter = pParty->mm8Roster.innCount();
    bool inParty4After = pParty->isRosterInParty(4);
    bool inParty34After = pParty->isRosterInParty(34);

    MM_INFO("[InnSave] active={} bench={} inparty4={} inparty34={}",
                 activeAfter, benchAfter, inParty4After ? 1 : 0, inParty34After ? 1 : 0);

    EXPECT_EQ(activeAfter, activeBefore);
    EXPECT_EQ(benchAfter, benchBefore);
    EXPECT_TRUE(inParty4After);
    EXPECT_TRUE(inParty34After);

    // AC2: the Inn ops still work on the state save/load just rebuilt - swapWithInn on the
    // companion (3) that was on the bench across the reload, then activateFromInn on the companion
    // (34) that swap just benched.
    ASSERT_TRUE(pParty->mm8Roster.isInInn(3));
    EXPECT_TRUE(pParty->swapWithInn(3, 34))
        << "swapWithInn must still work on a companion that just round-tripped through save/load.";
    EXPECT_TRUE(pParty->isRosterInParty(3));
    EXPECT_TRUE(pParty->mm8Roster.isInInn(34));

    ASSERT_TRUE(pParty->dismissRoster(1)); // Free a slot for activateFromInn below.
    ASSERT_EQ(pParty->activeCharacterCount(), 4);

    EXPECT_TRUE(pParty->activateFromInn(34))
        << "activateFromInn must still work on a companion that just round-tripped through save/load.";
    EXPECT_TRUE(pParty->isRosterInParty(34));
    EXPECT_EQ(pParty->activeCharacterCount(), 5);
}

// A monster spell with no mastery (MASTERY_NONE) hit `assert(false)` in AI_SpellAttack's buff switches and
// aborted the whole process (Murmurwoods casters, D6 return leg). Must now cast as Novice.
GAME_TEST(MM8, MonsterDayOfProtectionNoMasteryDoesNotAssert) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    size_t actorId = pActors.size();
    for (size_t i = 0; i < pActors.size(); i++) {
        if (pActors[i].CanAct()) {
            actorId = i;
            break;
        }
    }
    ASSERT_LT(actorId, pActors.size()) << "Expected at least one live actor to cast.";

    AIDirection dir;
    dir.uDistance = 1000;
    dir.uYawAngle = 0;
    dir.uPitchAngle = 0;

    Actor::AI_SpellAttack(static_cast<unsigned int>(actorId), &dir, SPELL_LIGHT_DAY_OF_PROTECTION, ABILITY_SPELL1,
                          CombinedSkillValue::none());
    EXPECT_TRUE(pActors[actorId].buffs[ACTOR_BUFF_DAY_OF_PROTECTION].Active());
}

// The unimplemented-spell warning in AI_SpellAttack used to index pMonsterStats->infos[monsterId]; an actor
// whose monsterId is outside the table (Murmurwoods) aborted assert-enabled builds inside the log line itself.
GAME_TEST(MM8, MonsterUnimplementedSpellOutOfRangeMonsterIdDoesNotAbort) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    size_t actorId = pActors.size();
    for (size_t i = 0; i < pActors.size(); i++) {
        if (pActors[i].CanAct()) {
            actorId = i;
            break;
        }
    }
    ASSERT_LT(actorId, pActors.size()) << "Expected at least one live actor to cast.";
    pActors[actorId].monsterId = static_cast<MonsterId>(0);

    AIDirection dir;
    dir.uDistance = 1000;
    dir.uYawAngle = 0;
    dir.uPitchAngle = 0;
    Actor::AI_SpellAttack(static_cast<unsigned int>(actorId), &dir, SPELL_NONE, ABILITY_SPELL1, CombinedSkillValue::none());
    SUCCEED();
}

// Harness-only survivable max-HP (`Character::_survivableHealthBonus`) must not survive `Party::Reset()` -
// otherwise a test that arms `survivable_hp` and never disarms it leaks +~100M max HP into the next test in the shard
// (canon-verify `check-character-record` read hp 100000000/100000000).
GAME_TEST(MM8, PartyResetClearsSurvivableHealthBonus) {
    REQUIRE_MM8();

    game.goToMainMenu();
    pParty->Reset();
    int retailMax = pParty->pCharacters[0].GetMaxHealth();
    for (Character &character : pParty->pCharacters)
        character._survivableHealthBonus = 100000000 - character.GetMaxHealth();
    pParty->survivableHp = 100000000;
    EXPECT_EQ(pParty->pCharacters[0].GetMaxHealth(), 100000000) << "arming precondition";

    pParty->Reset();
    EXPECT_EQ(pParty->pCharacters[0].GetMaxHealth(), retailMax);
    for (const Character &character : pParty->pCharacters)
        EXPECT_EQ(character._survivableHealthBonus, 0);
}

// The survivable lane's last CanAct leak. `RegeneratePartyHealthMana`'s "knock out / kill chars due to hp
// drain" block wrote UNCONSCIOUS/DEAD straight into `conditions`, bypassing the `SetCondition` guard. A party with
// no food and 15+ days without rest has its hp divided down every dawn (Engine.cpp starvation), so any hit then
// leaves health <= 0 and the next 5-minute regen tick killed every member -> canActCount()==0 ->
// GAME_STATE_PARTY_DIED (chain seg 5 step 168, hp 283k/100M -> 1, `party_dead`). Armed members must refuse it
// (counted in `_blockedConditionCounts`); an unarmed member keeps the retail kill.
GAME_TEST(MM8, SurvivableRegenDrainDoesNotKillArmedParty) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    int deathsBefore = pParty->uNumDeaths;
    Character &armed = pParty->pCharacters[0];
    armed._survivableConditions = true;
    armed.health = -59;  // what receiveDamage leaves behind once the unconscious/dead write is blocked
    armed.conditions.reset(CONDITION_UNCONSCIOUS);
    armed.conditions.reset(CONDITION_DEAD);

    pParty->last_regenerated = pParty->GetPlayingTime() - Duration::fromMinutes(10);
    RegeneratePartyHealthMana();
    EXPECT_TRUE(armed.CanAct()) << "armed member must not be knocked out/killed by the regen hp-drain pass";
    EXPECT_GT(pParty->canActCount(), 0);
    EXPECT_GT(armed._blockedConditionCounts[std::to_underlying(CONDITION_DEAD)] + armed._blockedConditionCounts[std::to_underlying(CONDITION_UNCONSCIOUS)], 0);
    updatePartyDeathState();
    EXPECT_NE(uGameState, GAME_STATE_PARTY_DIED);
    EXPECT_EQ(pParty->uNumDeaths, deathsBefore);

    // Default lane unchanged: an unarmed member at health <= 0 still goes down.
    armed._survivableConditions = false;
    armed.health = -59;
    pParty->last_regenerated = pParty->GetPlayingTime() - Duration::fromMinutes(10);
    RegeneratePartyHealthMana();
    EXPECT_FALSE(armed.CanAct());
    armed._survivableConditions = false;
    std::ranges::fill(armed._blockedConditionCounts, 0);
    armed.conditions.resetAll();
}

// A hostile 500 units out keeps still across the party's idle turn in turn-based mode: the world only moves while the
// monsters act, so five idle frames once a party member heads the turn queue leave its position and HP as they were.
GAME_TEST(MM8, TurnBasedIdleFreezesWorld) {
    REQUIRE_MM8();

    MonsterId monsterId = firstMm8EncounterMonsterId();
    ASSERT_NE(monsterId, MONSTER_INVALID);

    game.startNewGame();
    game.tick(5);
    pParty->_viewYaw = 0;
    Actor *monster = game.spawnMonster(pParty->pos + Vec3f(500, 0, 0), monsterId);
    game.tick(5);

    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enter turn-based mode.
    game.tick(1);
    ASSERT_TRUE(pParty->bTurnBasedModeOn);

    // The party's turn is up once a party member heads the queue with no initiative left to count down. Before that the
    // queue still steps forward each frame, so a monster can take its turn in the very next tick.
    auto partyTurnUp = [] {
        return !pTurnEngine->pQueue.empty() && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character &&
               pTurnEngine->pQueue[0].actor_initiative == 0;
    };
    for (int i = 0; i < 100 && !partyTurnUp(); i++)
        game.tick(10); // The monster takes its turns until the party is up.
    ASSERT_TRUE(partyTurnUp()) << "Expected the party's turn to come up.";

    auto hostileQueued = [monster] {
        return std::ranges::any_of(pTurnEngine->pQueue, [monster](const TurnBased_QueueElem &elem) {
            return elem.uPackedID == Pid(OBJECT_Actor, monster->id);
        });
    };
    EXPECT_TRUE(hostileQueued()) << "The hostile must join the turn queue before the party's turn is measured.";

    auto posTape = tapes.custom([monster] { return monster->pos; });
    auto hpTape = tapes.custom([monster] { return monster->hp; });
    auto stageTape = tapes.custom([] { return pTurnEngine->turn_stage; });
    auto headTape = tapes.custom(partyTurnUp);
    auto queuedTape = tapes.custom(hostileQueued);
    auto animTape = tapes.custom([monster] { return monster->currentActionAnimation; });
    auto stateTape = tapes.custom([monster] { return monster->aiState; });
    auto speedTape = tapes.custom([monster] { return monster->velocity.length(); });
    test.startTaping();
    for (int i = 0; i < 5; i++) {
        game.tick(10); // Five idle frames on the party's turn, no input.
        MM_INFO("[TBIdle] frame={} stage={} head_party={} head_init={} queued={} anim={} state={} speed={:.1f} dist={:.1f} pos=({:.1f},{:.1f}) hp={} queue_len={}",
                i, std::to_underlying(pTurnEngine->turn_stage), partyTurnUp(), pTurnEngine->pQueue[0].actor_initiative, hostileQueued(),
                std::to_underlying(monster->currentActionAnimation), std::to_underlying(monster->aiState),
                monster->velocity.length(), (monster->pos - pParty->pos).length(), monster->pos.x, monster->pos.y,
                monster->hp, pTurnEngine->pQueue.size());
    }
    test.stopTaping();

    EXPECT_TRUE(headTape.back());
    EXPECT_EQ(posTape.front(), posTape.back());
    EXPECT_EQ(hpTape.front(), hpTape.back());
    EXPECT_EQ(stageTape.back(), TE_ATTACK);
}

// Control for TurnBasedIdleFreezesWorld: the same hostile in real time walks over the same five idle frames.
GAME_TEST(MM8, RealTimeIdleMovesHostile) {
    REQUIRE_MM8();

    MonsterId monsterId = firstMm8EncounterMonsterId();
    ASSERT_NE(monsterId, MONSTER_INVALID);

    game.startNewGame();
    game.tick(5);
    pParty->_viewYaw = 0;
    Actor *monster = game.spawnMonster(pParty->pos + Vec3f(500, 0, 0), monsterId);
    game.tick(5);

    auto posTape = tapes.custom([monster] { return monster->pos; });
    test.startTaping();
    for (int i = 0; i < 5; i++)
        game.tick(10);
    test.stopTaping();

    EXPECT_FALSE(pParty->bTurnBasedModeOn);
    EXPECT_NE(posTape.front(), posTape.back());
}

// A melee fight in turn-based mode gives the party one action per turn: a turn comes up once the monsters have had
// theirs, the presses that spend it end it, and the fight resolves over several such turns.
GAME_TEST(MM8, TurnBasedFightResolvesOneActionPerTurn) {
    REQUIRE_MM8();

    MonsterId monsterId = firstMm8EncounterMonsterId();
    ASSERT_NE(monsterId, MONSTER_INVALID);

    game.startNewGame();
    game.tick(5);
    // Same melee setup as GAME_TEST(MM8, Combat): face +X, spawn in reach, keep the monster in reach and always hit.
    pParty->_viewYaw = 0;
    Actor *monster = game.spawnMonster(pParty->pos + Vec3f(200, 0, 0), monsterId);
    monster->moveSpeed = 1;
    monster->monsterInfo.ac = 0;
    game.tick(2);
    const int startingHp = monster->hp;
    ASSERT_GT(startingHp, 0);

    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enter turn-based mode.
    game.tick(1);
    ASSERT_TRUE(pParty->bTurnBasedModeOn);

    auto partyTurnUp = [] {
        return !pTurnEngine->pQueue.empty() && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character &&
               pTurnEngine->pQueue[0].actor_initiative == 0;
    };
    auto monsterDown = [monster] { return monster->aiState == AIState::Dying || monster->aiState == AIState::Dead; };

    // A party turn is one swing, taken once the party is up. The swing is followed by a movement stage that opens after
    // the party's recovery counts down, and the party's attack key ends it (INPUT_ACTION_ATTACK sets TE_FLAG_8_finished
    // in TE_MOVEMENT). Only that second press hands the turn back to the monsters.
    int swings = 0;
    int moveEnds = 0;
    while (!monsterDown() && swings < 40) {
        int waited = 0;
        for (; waited < 500 && !partyTurnUp() && pTurnEngine->turn_stage != TE_MOVEMENT && !monsterDown(); waited++)
            game.tick(10); // The monsters take their turns until the party is up or its movement stage opens.
        if (monsterDown() || (!partyTurnUp() && pTurnEngine->turn_stage != TE_MOVEMENT))
            break;

        if (pTurnEngine->turn_stage == TE_MOVEMENT) {
            game.pressAndReleaseKey(PlatformKey::KEY_A);
            game.tick(10);
            ++moveEnds;
            MM_INFO("[TBFight] end_movement={} waited={} stage={} party_up={}", moveEnds, waited,
                    std::to_underlying(pTurnEngine->turn_stage), partyTurnUp());
            continue;
        }

        const int hpBefore = monster->hp;
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick(10);
        ++swings;
        MM_INFO("[TBFight] swing={} waited={} hp_before={} monster_hp={} stage={}", swings, waited, hpBefore, monster->hp,
                std::to_underlying(pTurnEngine->turn_stage));
    }

    EXPECT_TRUE(monsterDown()) << "Expected the fight to end in " << swings << " swings. Starting hp=" << startingHp
                               << ", current hp=" << monster->hp;
    EXPECT_GT(swings, 0);
    EXPECT_LE(moveEnds, swings) << "More movement-ending presses than swings.";
    bool partyAlive = std::ranges::any_of(pParty->pCharacters, [](const Character &c) {
        return c.health > 0 && !c.conditions.has(CONDITION_DEAD);
    });
    EXPECT_TRUE(partyAlive) << "Expected at least one party character to still be alive after the fight.";
}

// The save path takes a snapshot in turn-based mode without refusing, and loading that snapshot resumes real-time play:
// the turn queue isn't saved, and loading ends the mode the same way it ends it on a load from real-time.
GAME_TEST(MM8, SaveWhileTurnBased) {
    REQUIRE_MM8();

    MonsterId monsterId = firstMm8EncounterMonsterId();
    ASSERT_NE(monsterId, MONSTER_INVALID);

    game.startNewGame();
    game.tick(5);
    pParty->_viewYaw = 0;
    game.spawnMonster(pParty->pos + Vec3f(500, 0, 0), monsterId);
    game.tick(5);

    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enter turn-based mode.
    game.tick(1);
    ASSERT_TRUE(pParty->bTurnBasedModeOn);
    ASSERT_FALSE(pTurnEngine->pQueue.empty());

    const auto savedGame = game.saveGame();
    MM_INFO("[TBSave] blob_bytes={} turn_based_at_save={} queue_len={}", savedGame.size(), pParty->bTurnBasedModeOn,
            pTurnEngine->pQueue.size());
    EXPECT_FALSE(savedGame.empty());

    game.loadGame(savedGame);
    game.tick(2);
    EXPECT_FALSE(pParty->bTurnBasedModeOn);
    EXPECT_TRUE(pTurnEngine->pQueue.empty());
}

// Devlin, Fredrick and Elsbeth joined with an empty hand and an empty bag, so roster.txt's Equipment column
// never reached the character. The item ids are roster.txt's own, in MM8's items.txt numbering.
GAME_TEST(MM8, RosterRecruitEquipment) {
    REQUIRE_MM8();
    game.startNewGame();

    ASSERT_TRUE(pParty->activateFromInn(1)) << "Devlin waits on the Inn bench from a new game.";
    ASSERT_TRUE(pParty->recruitRoster(2)) << "Fredrick joins with a free party slot.";
    ASSERT_TRUE(pParty->activateFromInn(7)) << "Elsbeth waits on the Inn bench from a new game.";

    // Journey Staff, Mace and Crude Dagger.
    const std::pair<int, ItemId> expected[] = {{1, static_cast<ItemId>(79)}, {2, static_cast<ItemId>(66)}, {7, static_cast<ItemId>(21)}};
    for (auto [rosterId, itemId] : expected) {
        const Character *member = nullptr;
        for (const Character &candidate : pParty->pCharacters)
            if (candidate.rosterId == rosterId)
                member = &candidate;
        ASSERT_NE(member, nullptr) << "roster id " << rosterId << " should be in the active party.";
        EXPECT_TRUE(member->wearsItem(itemId)) << "roster id " << rosterId << " should wear item " << static_cast<int>(itemId);
    }
}

// Spell book pages were a flat colour fill, the page pictures in EnglishD.lod were never loaded.
GAME_TEST(MM8, SpellbookPagesDrawTheirEnglishDPicture) {
    REQUIRE_MM8();

    struct PageCase {
        MagicSchool page;
        const char *picture;
        const char *frame;
    };
    for (const PageCase &pageCase : {PageCase{MAGIC_SCHOOL_FIRE, "sbf000", "fire"}, PageCase{MAGIC_SCHOOL_VAMPIRE, "sbv000", "vampire"}}) {
        game.startNewGame();
        game.tick(5);
        grantTorchLight(5);
        Character &character = pParty->pCharacters[0];
        character.pActiveSkills[skillForMagicSchool(pageCase.page)] = CombinedSkillValue(1, MASTERY_NOVICE);
        character.lastOpenedSpellbookPage = pageCase.page;

        ASSERT_NE(pBtn_Skull, nullptr);
        game.pressAndReleaseButton(BUTTON_LEFT, pBtn_Skull->rect.center().x, pBtn_Skull->rect.center().y);
        game.tick(3);
        ASSERT_EQ(current_screen_type, SCREEN_SPELL_BOOK);

        auto *book = dynamic_cast<GUIWindow_Spellbook *>(pGUIWindow_CurrentMenu.get());
        ASSERT_NE(book, nullptr);
        const GraphicsImage *background = book->pageBackground(pageCase.page);
        ASSERT_NE(background, nullptr) << pageCase.picture << " did not load from EnglishD.lod.";
        EXPECT_EQ(const_cast<GraphicsImage *>(background)->name(), pageCase.picture);

        if (dynamic_cast<NullRenderer *>(render) != nullptr)
            continue; // No framebuffer to read back under --headless.

        RgbaImage frame;
        game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
        ASSERT_EQ(frame.width(), 640);
        ASSERT_EQ(frame.height(), 480);
        std::filesystem::create_directories("test/output/jaj9703");
        Blob png = png::encode(frame);
        std::ofstream f(fmt::format("test/output/jaj9703/spellbook-{}.png", pageCase.frame), std::ios::binary);
        f.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
    }
}

// Script autonotes were never set, because the scripts name the variable 225 and the engine read it as an MM7 id.
GAME_TEST(MM8, ScriptAutonotesAreSetAndSaved) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    int lowEvent = -1, lowStep = 0, lowValue = 0, highEvent = -1, highStep = 0, highValue = 0;
    for (const EventTrigger &trigger : engine->_globalEventMap.enumerateTriggers(EVENT_Set)) {
        const auto &descr = engine->_globalEventMap.instruction(trigger.eventId, trigger.eventStep).data.variable_descr;
        if (descr.type != VAR_AutoNotes)
            continue;
        if (descr.value > 208 && highEvent < 0)
            std::tie(highEvent, highStep, highValue) = std::tuple(trigger.eventId, trigger.eventStep, int(descr.value));
        if (descr.value <= 208 && lowEvent < 0)
            std::tie(lowEvent, lowStep, lowValue) = std::tuple(trigger.eventId, trigger.eventStep, int(descr.value));
    }
    ASSERT_GE(lowEvent, 0);
    ASSERT_GE(highEvent, 0);

    auto lowBit = tapes.custom([&] { return bool(pParty->_autonoteBits[lowValue]); });
    auto highBit = tapes.custom([&] { return bool(pParty->_autonoteBits[highValue]); });
    test.startTaping();
    game.tick(1);
    (void)runEvent(EvtContext(EVT_SOURCE_GLOBAL, lowEvent), lowStep);
    (void)runEvent(EvtContext(EVT_SOURCE_GLOBAL, highEvent), highStep);
    game.tick(1);
    EXPECT_EQ(lowBit, tape(false, true));
    EXPECT_EQ(highBit, tape(false, true));
    test.stopTaping();

    Blob saved = game.saveGame();
    pParty->_autonoteBits.reset();
    game.loadGame(saved);
    EXPECT_TRUE(pParty->_autonoteBits[lowValue]);
    EXPECT_TRUE(pParty->_autonoteBits[highValue]);
}

// A portrait click with no building open crashed the engine, because the refresh dereferenced the missing house window.
GAME_TEST(MM8, HouseNpcPortraitClickWithNoHouseOpenIsIgnored) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    int brekish = 0;
    for (size_t i = 1; i < pNPCStats->pNPCData.size() && !brekish; i++)
        if (pNPCStats->pNPCData[i].name == "Brekish Onefang")
            brekish = static_cast<int>(i);
    ASSERT_NE(brekish, 0);

    houseNpcs.clear();
    houseNpcs.emplace_back(); // the list an earlier building leaves behind, with no portrait button
    initializeNPCDialogue(brekish, false);
    game.tick(3);
    ASSERT_EQ(current_screen_type, SCREEN_NPC_DIALOGUE);
    ASSERT_EQ(window_SpeakInHouse, nullptr);

    game.runGameRoutine([] { updateHouseNPCTopics(0); });
    game.tick(3);
    EXPECT_EQ(current_screen_type, SCREEN_NPC_DIALOGUE);
    houseNpcs.clear();
}

// A second portrait refresh inside a one-NPC house crashed the engine, because opening the house had already released and cleared the portrait button.
GAME_TEST(MM8, HouseNpcPortraitClickInsideSingleNpcHouseKeepsTheHouseOpen) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);

    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
        if (entered)
            createHouseUI(HOUSE_WEAPON_SHOP_EMERALD_ISLAND);
    });
    ASSERT_TRUE(entered);
    game.tick(5);
    ASSERT_NE(window_SpeakInHouse, nullptr);
    ASSERT_EQ(houseNpcs.size(), 1u);

    game.runGameRoutine([] { updateHouseNPCTopics(0); });
    game.tick(3);
    EXPECT_NE(window_SpeakInHouse, nullptr);
    EXPECT_EQ(current_screen_type, SCREEN_HOUSE);
}

// The in-game Save Game screen drew no scroll thumb under MM8. The thumb is MM8's bt_slide, drawn at the
// top of the groove (x=282, y=227) while no save is scrolled past; the background itself bakes no thumb.
GAME_TEST(MM8, InGameSaveScreenDrawsScrollThumb) {
    REQUIRE_MM8();
    if (dynamic_cast<NullRenderer *>(render) != nullptr)
        GTEST_SKIP() << "Needs a real GL framebuffer - run non-headless/--offscreen (see project notes).";

    game.startNewGame();
    game.tick(5);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    game.pressGuiButton("GameMenu_SaveGame");
    game.moveMouse(5, 5);
    game.tick(8);
    ASSERT_EQ(current_screen_type, SCREEN_SAVEGAME) << "Expected to be on the in-game Save Game screen.";

    RgbaImage frame;
    game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
    ASSERT_TRUE(assertFrameNotBlank(frame));

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj10957", ec);
    dumpPng("test/output/jaj10957/ingame_save_thumb.png", frame);

    ASSERT_TRUE(assets->hasIconsLodEntry("bt_slide")) << "MM8 install is missing icons.lod's 'bt_slide' thumb.";
    EXPECT_EQ(spriteMatchesFramePct(frame, assets->getImage_ColorKey("bt_slide"), {282, 227}, 0.0), 100.0)
        << "The bt_slide thumb isn't drawn at the top of the scroll groove.";
}

GAME_TEST(MM8, RestWithNoLivingCharacterClosesRestScreen) {
    // Resting with no living character crashed the engine in OnCancel::Update, after the rest screen had freed its button.
    REQUIRE_MM8();
    test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_REST);

    for (Character &character : pParty->pCharacters)
        character.health = 0;

    game.tick(); // The rest screen sees no living character and asks to close.
    game.tick(); // The close runs before the screen draws again.
    EXPECT_NE(current_screen_type, SCREEN_REST);

    game.tick(); // The party-down flow respawns the party and opens its dialogue.
    ASSERT_EQ(current_screen_type, SCREEN_NPC_DIALOGUE);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    EXPECT_EQ(current_screen_type, SCREEN_GAME);
    EXPECT_FALSE(engine->_messageQueue->haveMessages());
}

GAME_TEST(MM8, InGameSaveScreenThumbTravelsWithScroll) {
    // The scroll thumb moves down the groove as the save list scrolls, reaching the groove's last row at the end.
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(5);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    // The new-save slot plus 13 saves make 14 rows, four more than the 10 visible ones.
    ufs->remove("saves"); // Saves left by earlier tests in the shard add rows and shrink the per-scroll thumb travel.
    for (int i = 0; i < 13; i++)
        ufs->write(fmt::format("{}/save{:03}.mm7", "saves", i), game.saveGame());

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3);
    game.pressGuiButton("GameMenu_SaveGame");
    game.moveMouse(5, 5);
    game.tick(8);
    ASSERT_EQ(current_screen_type, SCREEN_SAVEGAME) << "Expected to be on the in-game Save Game screen.";

    ASSERT_TRUE(assets->hasIconsLodEntry("bt_slide")) << "MM8 install is missing icons.lod's 'bt_slide' thumb.";
    Ptr<GraphicsImage> thumb = assets->getImage_ColorKey("bt_slide");
    constexpr int kThumbYPerScroll[] = {227, 269, 312, 355, 398};
    ASSERT_EQ(saveLoadMenu()->slots().size(), 14u);
    const bool hasGl = dynamic_cast<NullRenderer *>(render) == nullptr;

    std::error_code ec;
    std::filesystem::create_directories("test/output/jaj11234", ec);
    for (int scroll = 0; scroll < std::ssize(kThumbYPerScroll); scroll++) {
        if (scroll > 0) {
            game.moveMouse(281 + 9, 418 + 9); // Down arrow, 18x18 at (281, 418).
            game.tick(1);
            game.pressAndReleaseButton(BUTTON_LEFT, 281 + 9, 418 + 9);
            game.tick(2); // The release queues UIMSG_DownArrow, which the save menu handles one frame later.
            for (int extraTicks = 0; saveLoadMenu()->scrollPosition() != scroll && extraTicks < 5; extraTicks++)
                game.tick(1); // A GL frame can take the click a frame or more later than a headless one.
            game.tick(1); // A screenshot right after the frame that draws the new thumb position shows the previous frame.
        }
        ASSERT_EQ(saveLoadMenu()->scrollPosition(), scroll) << "The save list isn't scrolled to step " << scroll << ".";
        if (!hasGl)
            continue; // The thumb pixels need a real GL framebuffer.

        RgbaImage frame;
        game.runGameRoutine([&] { frame = render->MakeFullScreenshot(); });
        ASSERT_TRUE(assertFrameNotBlank(frame));
        dumpPng(fmt::format("test/output/jaj11234/ingame_save_thumb_scroll{}.png", scroll), frame);

        EXPECT_EQ(spriteMatchesFramePct(frame, thumb, {282, kThumbYPerScroll[scroll]}, 0.0), 100.0)
            << "The bt_slide thumb isn't at its travel position for scroll " << scroll << ".";
    }
}

GAME_TEST(MM8, RecruitSeatedInnCompanionWithRoom) {
    // A companion seated at the Inn by a quest bit refused a join with "party is full" although the party had room.
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    ASSERT_TRUE(pParty->recruitRoster(4));
    ASSERT_TRUE(pParty->recruitRoster(34));
    ASSERT_TRUE(pParty->recruitRoster(2));
    ASSERT_TRUE(pParty->dismissRoster(4));
    ASSERT_TRUE(pParty->mm8Roster.isInInn(4));
    ASSERT_EQ(pParty->activeCharacterCount(), 3);
    ASSERT_TRUE(pParty->mm8Roster.isInInn(1)); // Devlin waits on the bench from a new game.

    EXPECT_TRUE(pParty->recruitRoster(1));
    EXPECT_TRUE(pParty->isRosterInParty(1));
    EXPECT_FALSE(pParty->mm8Roster.isInInn(1));
    EXPECT_EQ(pParty->activeCharacterCount(), 4);
}
