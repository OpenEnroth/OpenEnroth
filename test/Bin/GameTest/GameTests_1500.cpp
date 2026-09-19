#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <unordered_set>
#include <ranges>
#include <string>
#include <tuple>
#include <utility>
#include <regex>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Engine/Tables/ItemTable.h"
#include "Engine/Data/ItemData.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Engine.h"
#include "Engine/Random/Random.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Objects/SpriteObject.h"

#include "Library/Random/SequentialRandomEngine.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"
#include "Engine/Graphics/BspRenderer.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Evt/EvtInterpreter.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Snapshots/EntitySnapshots.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Media/MediaPlayer.h"

#include "GameTestCommon.h"

static std::set<int> revealedSectors() {
    std::set<int> result;
    for (const BLVFace &face : pIndoor->faces)
        if (!face.isPortal() && (face.attributes & FACE_SeenByParty)) // A seen portal doesn't tell which of its two sectors was revealed.
            result.insert(face.sectorId);
    return result;
}

// 1500

GAME_TEST(Issues, Issue1502) {
    // HP and SP sitting above the maximum, e.g. after Day of the Gods expired, were snapped down to the maximum by
    // the next regeneration tick.
    for (bool keepOverflow : {true, false}) {
        SCOPED_TRACE(fmt::format("keepOverflow={}", keepOverflow));
        test.prepareForNextTest(10000, RANDOM_ENGINE_MERSENNE_TWISTER); // 10 realtime seconds per frame.
        engine->config->gameplay.RegenKeepsOverflow.setValue(keepOverflow);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();

        Character &overflowing = pParty->pCharacters[2];
        Character &wounded = pParty->pCharacters[3];
        for (Character *character : {&overflowing, &wounded}) {
            ASSERT_GT(character->GetMaxMana(), 0);
            character->pCharacterBuffs[CHARACTER_BUFF_REGENERATION].Apply(pParty->GetPlayingTime() + Duration::fromDays(1), MASTERY_EXPERT, 1, 0, 0);
            Item ring(ITEM_BRASS_RING);
            ring.specialEnchantment = ITEM_ENCHANTMENT_OF_MANA;
            character->inventory.equip(ITEM_SLOT_RING1, ring);
        }
        overflowing.health = overflowing.GetMaxHealth() + 20;
        overflowing.mana = overflowing.GetMaxMana() + 20;
        wounded.health = 1;
        wounded.mana = 0;

        game.tick(36);

        EXPECT_EQ(wounded.health, wounded.GetMaxHealth());
        EXPECT_EQ(wounded.mana, wounded.GetMaxMana());
        if (keepOverflow) {
            EXPECT_EQ(overflowing.health, overflowing.GetMaxHealth() + 20);
            EXPECT_EQ(overflowing.mana, overflowing.GetMaxMana() + 20);
        } else {
            // The vanilla snap.
            EXPECT_EQ(overflowing.health, overflowing.GetMaxHealth());
            EXPECT_EQ(overflowing.mana, overflowing.GetMaxMana());
        }
    }
}

GAME_TEST(Issues, Issue1503) {
    // A new game could be started with fewer than 4 skills selected for a character.
    auto screenTape = tapes.screen();
    auto messagesTape = tapes.messageBoxes();
    test.startTaping();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The main menu closes, and party creation opens.
    game.pressGuiButton("PartyCreation_RemoveSkill4_0"); // Take away the first character's fourth skill, Armsmaster.
    game.tick();
    game.pressGuiButton("PartyCreation_OK");
    game.tick(2); // With all four skills a new game would start here.
    EXPECT_EQ(messagesTape.flatten(), tape("Create Party cannot be completed unless you have assigned all characters 2 extra skills and have spent all of your bonus points."));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_PARTY_CREATION)); // From the main menu into party creation, and no further.
}

GAME_TEST(Issues, Issue1510) {
    // A wizard in melee range of the party stood there and didn't attack. The wall behind him counted as if it stood
    // between him and the party.
    game.startNewGame();
    game.teleportTo(MAP_WALLS_OF_MIST, Vec3f(-1822, -3245, -95), 180); // A diagonal wall runs past the party and ends up behind the wizard.
    test.startTaping();
    int wizardId = game.spawnMonster(pParty->pos + Vec3f(-200, 0, 0), MONSTER_MAGE_B, SPAWN_STATIONARY)->id; // In melee range.
    auto stateTape = actorTapes.aiState(wizardId);
    game.tick(60); // Half of the time the wizard casts Hour of Power on himself before he shoots.
    EXPECT_CONTAINS(stateTape, AttackingRanged1); // He shoots at the party.
}

GAME_TEST(Issues, Issue1511) {
    // Loading a save made on another map by double clicking it in the load menu crashed the game.
    auto mapTape = tapes.map();
    game.startNewGame();
    test.startTaping();
    game.tick(2);

    // Save on Emerald Island into slot 0.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(2);
    game.doubleClickGuiButton("SaveMenu_Slot0");
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick(2);
    game.pressGuiButton("SaveMenu_Save");
    game.tick(10);
    ASSERT_TRUE(ufs->exists("saves/save000.mm7"));

    // Double-click-load it from a different map.
    game.teleportTo(MAP_ERATHIA, Vec3f(14207, -21526, 0), 270);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(3);
    game.doubleClickGuiButton("LoadMenu_Slot0");
    game.tick(2);
    game.skipLoadingScreen();
    game.tick(2);
    EXPECT_EQ(current_screen_type, SCREEN_GAME);
    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_ERATHIA, MAP_EMERALD_ISLAND));
}

GAME_TEST(Issues, Issue1515) {
    // Monsters casting dispel magic a few frames apart were heard only once.
    constexpr int wizardCount = 4;
    auto soundsTape = tapes.sounds();
    auto eyeTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_WIZARD_EYE].Active(); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest(); // Gives the party wizard eye, and a monster only dispels when the party has a buff.

    engine->config->debug.NoActors.setValue(false);
    for (int i = 0; i < wizardCount; i++) {
        Actor *wizard = game.spawnMonster(pParty->pos + Vec3f(0, 700 + 100 * i, 0), MONSTER_MAGE_B);
        wizard->monsterInfo.spell1Id = SPELL_LIGHT_DISPEL_MAGIC;
        wizard->monsterInfo.spell1UseChance = 100;
        game.tick(); // Each wizard casts a few frames after the one before it.
    }
    game.tick(100);

    EXPECT_EQ(eyeTape, tape(true, false)); // The first cast took wizard eye down.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_RechargeItem), wizardCount);
}

GAME_TEST(Issues, Issue1516) {
    // Minimap zoom was reset on every save load and map change.
    auto press = [&](PlatformKey key, int count) {
        for (int i = 0; i < count; i++) {
            game.pressAndReleaseKey(key);
            game.tick();
        }
    };

    game.startNewGame();
    EXPECT_EQ(viewparams->uMinimapZoom, 512);
    Blob save = game.saveGame();
    press(PlatformKey::KEY_SUBTRACT, 1);
    EXPECT_EQ(viewparams->uMinimapZoom, 512); // Already at the outdoor minimum.
    press(PlatformKey::KEY_ADD, 3);
    EXPECT_EQ(viewparams->uMinimapZoom, 2048); // Outdoor maximum, the last press did nothing.

    game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-5100, 2100, 0), 0);
    EXPECT_EQ(viewparams->uMinimapZoom, 1024); // Indoor and outdoor maps each have a zoom of their own.
    press(PlatformKey::KEY_ADD, 3);
    EXPECT_EQ(viewparams->uMinimapZoom, 4096); // Indoor maximum, the last press did nothing.
    press(PlatformKey::KEY_SUBTRACT, 5);
    EXPECT_EQ(viewparams->uMinimapZoom, 256); // Indoor minimum, the last press did nothing.

    game.loadGame(save);
    EXPECT_EQ(viewparams->uMinimapZoom, 2048); // The save predates the zooming, the zoom isn't stored in it.
    game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-5100, 2100, 0), 0);
    EXPECT_EQ(viewparams->uMinimapZoom, 256);
}

GAME_TEST(Issues, Issue1519) {
    // The Baby Dragon's popup had no description.
    auto textsTape = tapes.allGUIWindowsText();
    game.startNewGame();
    pNPCStats->pNPCData[57].flags |= NPC_HIRED; // The Baby Dragon.
    test.startTaping();
    game.hoverGuiButton("Game_Hireling2"); // The Baby Dragon's portrait, Margaret has the first one.
    game.tick();
    game.pressButton(BUTTON_RIGHT); // The popup shows while the button is held.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    EXPECT_CONTAINS(textsTape.flatten(), "Baby Dragon"); // The title, which was all that the popup had with the bug.
    EXPECT_CONTAINS(textsTape.flatten(), [] (std::string_view text) { return text.starts_with("The Baby Dragon grants all Warlocks in the party a bonus"); });
}

GAME_TEST(Issues, Issue1521) {
    // Enemies spawned in mob pack stuck
    test.playTraceFromTestData("issue_1521.mm7", "issue_1521.json");

    // make sure actors are not stuck
    constexpr Vec3f mobPos(9120, -25168, 703);
    auto mobDist = [&mobPos](const Actor& a) { return (a.pos - mobPos).length(); };
    auto mobToMobDist = [](const Actor& a, const Actor& b) { return (a.pos - b.pos).length(); };

    // make sure actors have moved from their spawn point
    EXPECT_GT(mobDist(pActors[37]), 512.0f);
    EXPECT_GT(mobDist(pActors[38]), 512.0f);
    EXPECT_GT(mobDist(pActors[39]), 512.0f);
    // and that they are not stuck to each other
    EXPECT_GT(mobToMobDist(pActors[37], pActors[38]), 512.0f);
    EXPECT_GT(mobToMobDist(pActors[38], pActors[39]), 512.0f);
}

GAME_TEST(Issues, Issue1522) {
    // Wizards never summoned light elementals in a dungeon. They should do it both in dungeons and outdoors.
    std::vector<std::tuple<MapId, Vec3f, int, Vec3f>> cases = {
        {MAP_WALLS_OF_MIST, Vec3f(8447, -25301, -703), 11, Vec3f(9120, -25168, -703)}, // A dungeon. The wizards stand where the map's own mages do.
        {MAP_TATALIA, Vec3f(4400, 11800, 3072), 0, Vec3f(5100, 11800, 3072)} // Outdoors, in an open field.
    };

    for (const auto &[mapId, partyPos, yaw, wizardsPos] : cases) {
        SCOPED_TRACE(fmt::format("mapId={}", std::to_underlying(mapId)));
        test.prepareForNextTest();
        auto monsterIdsTape = actorTapes.monsterIds();
        engine->config->debug.NoDamage.setValue(true); // The wizards would kill a new party.
        game.startNewGame();
        engine->config->debug.NoActors.setValue(true); // Keeps the map's own monsters away, the tape should only have the wizards and what they summon.
        game.teleportTo(mapId, partyPos, yaw);
        engine->config->debug.NoActors.setValue(false);
        test.startTaping();
        for (int i = 0; i < 10; i++)
            game.spawnMonster(wizardsPos, MONSTER_MAGE_B, SPAWN_STATIONARY);
        game.tick(300); // The wizards fight, and each time they choose what to do next they have a chance of 5% to summon.
        EXPECT_EQ(monsterIdsTape.flatten().sort().unique(), tape(MONSTER_ELEMENTAL_LIGHT_B, MONSTER_MAGE_B)); // Light elementals joined the wizards, and no other monsters.
    }
}

GAME_TEST(Issues, Issue1524) {
    // The Queen of the Dead cast Pain Reflection without its sound. A monster could only play one sound at a time, and
    // the cry that starts each cast was still playing. Every cast should have its sound.
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoDamage.setValue(true); // The queen would kill a new party.
    game.startNewGame();
    test.startTaping();
    int queenId = game.spawnMonster(pParty->pos + Vec3f(0, 700, 0), MONSTER_NECROMANCER_C, SPAWN_STATIONARY)->id;
    auto reflectionTape = actorTapes.hasBuff(queenId, ACTOR_BUFF_PAIN_REFLECTION);
    game.tick(750); // The queen acts every few seconds, and one time in three she casts Pain Reflection.
    EXPECT_EQ(reflectionTape, tape(false, true)); // One cast, the spell lasts longer than this test.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_Sacrifice2), 1); // One sound of the spell.
}

GAME_TEST(Issues, Issue1532) {
    // Can cast too many firespikes
    game.startNewGame();
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    auto statusTape = tapes.statusBar();

    // keep casting till the spell fails
    while (engine->_statusBar->get() != "Spell failed") {
        if (pParty->pCharacters[0].CanAct())
            pushSpellOrRangedAttack(SPELL_FIRE_FIRE_SPIKE, 0, CombinedSkillValue(10, MASTERY_GRANDMASTER), 0);
        game.tick(1);
    }

    // count should be 9 for gm
    EXPECT_EQ(9, std::ranges::count_if(pSpriteObjects, [](const SpriteObject& object) {
        return object.spriteId != SPRITE_NULL &&
            object.uObjectDescID != 0 && // exploded fire spikes have no DescID
            object.uSpellID == SPELL_FIRE_FIRE_SPIKE &&
            object.spell_caster_pid == Pid(OBJECT_Character, 0);
        })
    );
}

GAME_TEST(Issues, Issue1535) {
    // A spell that was cast in the last frame of a test crashed the game on the way to the next test.
    for (bool isLastFrame : {false, true}) {
        SCOPED_TRACE(fmt::format("isLastFrame={}", isLastFrame));
        auto spritesTape = tapes.sprites();
        game.startNewGame();
        engine->config->debug.AllMagic.setValue(true);
        test.startTaping();
        game.castSpell(0, SPELL_FIRE_METEOR_SHOWER);
        if (!isLastFrame)
            game.tick(); // The meteors appear.
        EXPECT_EQ(spritesTape.back().contains(SPRITE_SPELL_FIRE_METEOR_SHOWER), !isLastFrame);
        test.prepareForNextTest(); // This call used to assert when the spell hadn't gone off yet.
    }
}

GAME_TEST(Issues, Issue1536) {
    // Unable to climb out of the boat in Castle Gloaming
    test.playTraceFromTestData("issue_1536.mm7", "issue_1536.json");
    EXPECT_GT(pParty->pos.z, -2235.0f); // party has escape boat and is on dock
}

GAME_TEST(Issues, Issue1547) {
    // Crash when attacking when no actors are around
    engine->config->debug.NoActors.setValue(true);

    auto actorsTape = actorTapes.totalCount();
    auto activeCharTape = tapes.activeCharacterIndex();
    game.startNewGame();
    test.startTaping();
    game.tick();
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Attack with each char - this shouldn't crash.
        game.tick();
    }
    test.stopTaping();

    EXPECT_EQ(actorsTape, tape(0));
    EXPECT_EQ(activeCharTape, tape(0, 1, 2, 3, -1)); // All chars attacked.
}

GAME_TEST(Issues, Issue1569) {
    // Armorers didn't teach Chain.
    auto houseTape = tapes.house();
    auto dialogueTape = tapes.dialogueType();
    auto chainTape = charTapes.hasSkill(0, SKILL_CHAIN);
    auto goldTape = tapes.gold();
    game.startNewGame();
    pParty->SetGold(1000);
    test.startTaping();
    game.teleportTo(MAP_ERATHIA, Vec3f(-15948, 4020, 769), 90); // In front of the door of Queen Catherine's Smithy.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option3"); // Learn Skills.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Chain. Leather's topic comes before it and is hidden because Zoltan has the skill.
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_ARMOR_SHOP_ERATHIA)); // Visited the shop.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_LEARN_SKILLS, DIALOGUE_LEARN_CHAIN));
    EXPECT_EQ(chainTape, tape(false, true)); // Learned chain mail.
    EXPECT_EQ(goldTape.delta(), -500); // And paid for it.
}

GAME_TEST(Issues, Issue1579a) {
    // Playing a fullscreen movie leaked memory. The ASan build's leak check catches it, this test only has to play one.
    auto screenTape = tapes.screen();
    auto movieTape = tapes.custom([] { return pMediaPlayer->IsMoviePlaying(); });
    auto movieNameTape = tapes.movies();
    engine->config->debug.NoVideo.setValue(false);
    test.startTaping();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    game.pressGuiButton("PartyCreation_OK");
    game.tick(10); // Intro Post is playing, PlayBink presents one movie frame per tick.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.skipLoadingScreen();
    EXPECT_CONTAINS(screenTape, SCREEN_VIDEO);
    EXPECT_EQ(movieTape, tape(false, true, false));
    EXPECT_EQ(movieNameTape.flatten(), tape("Intro Post"));
}

GAME_TEST(Issues, Issue1579b) {
    // Playing a house movie leaked memory. The ASan build's leak check catches it, this test only has to play one.
    auto houseTape = tapes.house();
    auto movieTape = tapes.custom([] { return pMediaPlayer->IsMoviePlaying(); });
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(false);
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(11648, 7430, 96), 90); // In front of the door of Tellmar Residence, facing it.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    auto start = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - start < std::chrono::seconds(2))
        game.tick(); // House movies run on wall-clock time, and this one ends and restarts in the meantime.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    EXPECT_CONTAINS(houseTape, HOUSE_EMERALD_ISLAND_TELLMAR_RESIDENCE);
    EXPECT_EQ(movieTape, tape(false, true, false));
}

GAME_TEST(Issues, Issue1597) {
    // Test that generated amulets with high enough treasure level have enchantment on them
    Item item;
    int attrEnchantmentsNum = 0;
    int specialEnchantmentsNum = 0;
    for (int i = 0; i < 100; i++) {
        pItemTable->generateItem(ITEM_TREASURE_LEVEL_5, RANDOM_ITEM_AMULET, &item);
        if (item.standardEnchantment)
            attrEnchantmentsNum++;
        if (item.specialEnchantment != ITEM_ENCHANTMENT_NULL)
            specialEnchantmentsNum++;
    }
    EXPECT_NE(attrEnchantmentsNum, 0);
    EXPECT_NE(specialEnchantmentsNum, 0);
}

// 1600

GAME_TEST(Issues, Issue1655) {
    // Assertion in CalcSpellDamage failed b/c an actor is trying to cast SPELL_NONE.
    auto stateTape = actorTapes.aiState(73);
    auto expressionsTape = charTapes.portraits();
    test.playTraceFromTestData("issue_1655.mm7", "issue_1655.json");
    EXPECT_EQ(stateTape, tape(AttackingMelee));

    // Check that we have received quite a beating.
    //
    // The bug here was that the blasterguy had SPELL_NONE as one of the special attacks with a probability of 15%. So
    // we need to roll attack enough times for this code path to trigger even upon retracing. 0.85^25 = ~2% chance not
    // to trigger the relevant codepath.
    EXPECT_EQ(pActors[73].monsterInfo.id, MONSTER_BLASTERGUY_C);
    EXPECT_EQ(pActors[73].monsterInfo.spell1Id, SPELL_NONE);
    EXPECT_EQ(pActors[73].monsterInfo.spell1UseChance, 15);
    auto beatingsTape = expressionsTape.filter([] (const auto &expressions) {
        return expressions.containsAny(PORTRAIT_DMGRECVD_MINOR, PORTRAIT_DMGRECVD_MODERATE, PORTRAIT_DMGRECVD_MAJOR);
    });
    EXPECT_GE(beatingsTape.size(), 25);
}

GAME_TEST(Issues, Issue1657) {
    // A new game started after canceling the entry into a dungeon put the party in the wrong place.
    auto screenTape = tapes.screen();
    auto placeTape = tapes.custom([] { return std::pair(engine->_currentLoadedMapId, pParty->pos.toInt()); });
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_ERATHIA, Vec3f(-18136, 15494, 132), 180); // In front of the Erathian Sewers.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Asks whether to enter.
    game.tick();
    game.pressGuiButton("Transition_No"); // Stay outside.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_INPUT_BLV, SCREEN_GAME)); // Asked to enter and declined.
    game.startNewGame();
    EXPECT_EQ(placeTape.back(), std::pair(MAP_EMERALD_ISLAND, Vec3i(12552, 800, 193))); // The starting point of a new game.
}

GAME_TEST(Issues, Issue1665) {
    // The party couldn't get into the tunnel under the prison bed in Castle Harmondale.
    auto sectorTape = tapes.custom([] { return pBLVRenderParams->uPartySectorID; });
    auto zTape = tapes.custom([] { return static_cast<int>(std::floor(pParty->pos.z)); });
    game.startNewGame();
    game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(1400, -1488, -1535), 0); // In the prison cell, facing the middle of the bed.
    auto bedTape = tapes.doorState(10);
    test.startTaping();

    game.pointMouseAtFace(390); // The side of the bed facing the party.
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(26); // The bed slides aside.
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(10); // Down the chute and onto the tunnel floor.
    game.releaseKey(PlatformKey::KEY_UP);
    game.pressKey(PlatformKey::KEY_LEFT);
    game.tick(10); // Turn around.
    game.releaseKey(PlatformKey::KEY_LEFT);
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(14); // Up the chute and back into the cell.
    game.releaseKey(PlatformKey::KEY_UP);

    ASSERT_EQ(bedTape, tape(DOOR_OPEN, DOOR_CLOSING, DOOR_CLOSED));
    EXPECT_EQ(sectorTape, tape(8, 14, 8));
    EXPECT_EQ(zTape.min(), -1761); // The tunnel floor.
    EXPECT_EQ(zTape.back(), -1536); // The cell floor.
}

GAME_TEST(Issues, Issue1666) {
    // Going up a slope with water flowing down it played the splash sound over and over.
    test.prepareForNextTest(16, RANDOM_ENGINE_MERSENNE_TWISTER); // 60 fps. With frames of 100 ms the bug played only one more splash.
    auto soundsTape = tapes.sounds();
    auto zTape = tapes.custom([] { return static_cast<int>(pParty->pos.z); });
    game.startNewGame();
    game.teleportTo(MAP_ERATHIA, Vec3f(-17603, 15493, 1), 180); // In the water in front of the Erathian Sewers.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_X); // Jump.
    game.tick(60); // The party lands in the water.
    EXPECT_EQ(zTape.back(), 1); // At the foot of the slope.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_splash), 1);
    game.pressKey(PlatformKey::KEY_UP); // Run up the water that flows out of the sewers, to their door.
    game.tick(80);
    game.releaseKey(PlatformKey::KEY_UP);
    game.tick();
    EXPECT_EQ(zTape.back(), 164); // At the door.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_splash), 1); // Only the one from the jump. With the bug the run splashed nine more times.
}

GAME_TEST(Issues, Issue1671) {
    // Falling from height outdoors onto models doesnt cause damage
    auto health = tapes.totalHp();
    auto expressionTape = charTapes.portrait(2);
    auto modelTape = tapes.custom([]() {bool on_water = false; int bmodel_pid = 0;
        float floor_level = ODM_GetFloorLevel(pParty->pos, &on_water, &bmodel_pid);
        return bmodel_pid; });
    test.playTraceFromTestData("issue_1671.mm7", "issue_1671.json");
    EXPECT_LT(health.back(), health.front()); // party has taken damage from fall
    EXPECT_CONTAINS(expressionTape, PORTRAIT_FEAR);
    EXPECT_NE(modelTape.back(), 0); // landed on a model
}

GAME_TEST(Issues, Issue1673) {
    // Actors can spawn in "NoActor" debug mode
    auto recordOnce = [&] {
        engine->config->debug.WizardEye.setValue(true);
        auto actorsTape = actorTapes.totalCount();
        game.startNewGame();
        test.startTaping();
        game.tick();
        for (int i = 0; i < 5; i++) {
            spawnMonsters(0, MONSTER_TIER_INVALID, 5, pParty->pos + Vec3f(0, 1000, 0), 0, i); // Spawning dragonflies in front of the party.
            game.tick();
        }
        test.stopTaping();
        return actorsTape;
    };

    auto enabledTape = recordOnce();
    test.prepareForNextTest();
    engine->config->debug.NoActors.setValue(true);
    auto disabledTape = recordOnce();

    EXPECT_EQ(enabledTape.delta(), +25); // Monster spawning works.
    EXPECT_EQ(disabledTape, tape(0)); // But not when actors are disabled.
}

GAME_TEST(Issues, Issue1685) {
    // Lich jar item name was "Kolya' jar" / "Nicholas's jar" instead of "Kolya's jar" / "Nicholas' jar"
    game.startNewGame();
    pParty->pCharacters[0].name = "Kolya";
    pParty->pCharacters[1].name = "Nicholas";

    Item jar1;
    jar1.itemId = ITEM_QUEST_LICH_JAR_FULL;
    jar1.lichJarCharacterIndex = 0;

    Item jar2;
    jar2.itemId = ITEM_QUEST_LICH_JAR_FULL;
    jar2.lichJarCharacterIndex = 1;

    pParty->pCharacters[0].inventory.add(jar1);
    pParty->pCharacters[1].inventory.add(jar2);

    EXPECT_EQ(jar1.GetIdentifiedName(), "Kolya's Jar");
    EXPECT_EQ(jar2.GetIdentifiedName(), "Nicholas' Jar");
}

GAME_TEST(Issues, Issue1698) {
    // Control Undead is a Dark Magic spell, but its vanilla description erroneously
    // references Mind Magic (patched post-load in SpellStats::Initialize, issue #1698).
    // The fix replaces those occurrences in every description string for
    // SPELL_DARK_CONTROL_UNDEAD. For non-English locales the source text does not
    // contain the English wording, so the assertions below pass vacuously.
    const SpellInfo &controlUndead = pSpellStats->pInfos[SPELL_DARK_CONTROL_UNDEAD];
    EXPECT_FALSE(controlUndead.pDescription.contains("Mind Magic"));
    EXPECT_FALSE(controlUndead.pBasicSkillDesc.contains("Mind Magic"));
    EXPECT_FALSE(controlUndead.pExpertSkillDesc.contains("Mind Magic"));
    EXPECT_FALSE(controlUndead.pMasterSkillDesc.contains("Mind Magic"));
    EXPECT_FALSE(controlUndead.pGrandmasterSkillDesc.contains("Mind Magic"));
}

GAME_TEST(Issues, Issue1721) {
    // Master Dagger triple-damage backstab chance was hardcoded at 10%. Per
    // GrayFace's documentation of the vanilla bug it should scale at 1% per
    // dagger skill point (issue #1721).
    //
    // To make the proc rate exactly checkable, equip a scratch dagger with no
    // damage dice and a flat +1 damage modifier: a normal hit always deals 1
    // and a backstab always deals 3, so the proc is detectable with no roll
    // noise. With no damage dice the only RNG draw per attack is the proc roll,
    // so a SequentialRandomEngine returns 0, 1, ..., 99 cyclically across the
    // 4000 attacks -- each percentile value occurs exactly 40 times, hence the
    // proc count is exactly 40 * skillLevel.
    constexpr int trials = 4000;

    // Repurpose an unused item-table slot as the constant-damage dagger so this
    // test doesn't depend on the real dagger's stats. Start from a real dagger
    // (valid type / sprite / equip slot) and override only the damage fields.
    constexpr ItemId scratchDaggerId = ITEM_160;
    ItemData savedItemData = pItemTable->items[scratchDaggerId];
    ItemData &scratchDagger = pItemTable->items[scratchDaggerId];
    scratchDagger = pItemTable->items[ITEM_DAGGER];
    scratchDagger.skill = SKILL_DAGGER;
    scratchDagger.damageDice = 0;
    scratchDagger.damageRoll = 0;
    scratchDagger.damageMod = 1;

    Character character;
    Item dagger;
    dagger.itemId = scratchDaggerId;
    character.inventory.equip(ITEM_SLOT_MAIN_HAND, dagger);
    Item *equippedDagger =
        character.inventory.functionalEntry(ITEM_SLOT_MAIN_HAND).get();
    ASSERT_NE(equippedDagger, nullptr);

    SequentialRandomEngine engine;
    RandomEngine *savedGrng = grng;
    grng = &engine;

    auto countProcs = [&](int skillLevel) {
        engine.seed(0);
        character.pActiveSkills[SKILL_DAGGER] =
            CombinedSkillValue(skillLevel, MASTERY_MASTER);
        int procs = 0;
        for (int i = 0; i < trials; ++i) {
            int dmg = character.CalculateMeleeDmgToEnemyWithWeapon(
                equippedDagger, MONSTER_INVALID, false);
            if (dmg == 3) {
                ++procs;
            } else {
                EXPECT_EQ(dmg, 1);
            }
        }
        return procs;
    };

    // 1% proc per skill point => exactly 40 * level procs over 4000 attacks.
    EXPECT_EQ(countProcs(10), 40 * 10);
    EXPECT_EQ(countProcs(30), 40 * 30);

    // Below Master mastery the backstab must never fire, regardless of level;
    // the proc roll is short-circuited so no RNG is consumed here.
    character.pActiveSkills[SKILL_DAGGER] =
        CombinedSkillValue(60, MASTERY_EXPERT);
    for (int i = 0; i < trials; ++i) {
        int dmg = character.CalculateMeleeDmgToEnemyWithWeapon(
            equippedDagger, MONSTER_INVALID, false);
        EXPECT_EQ(dmg, 1);
    }

    grng = savedGrng;
    pItemTable->items[scratchDaggerId] = savedItemData;
}

GAME_TEST(Prs, Pr1694) {
    // Having a dir ending with .mm7 in /saves shouldn't trip the engine.
    ufs->write("saves/dir.mm7/1.txt", Blob());

    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(5);
    game.pressGuiButton("LoadMenu_Slot0"); // Should not crash.
    game.tick(1);

    EXPECT_TRUE(saveLoadMenu()->slots().empty()); // No saves listed.
}

// 1700

GAME_TEST(Issues, Issue1706) {
    // Collisions - Getting out of bounds in The temple of the Light
    auto ypos = tapes.custom([]() { return static_cast<int>(pParty->pos.y); });
    test.playTraceFromTestData("issue_1706.mm7", "issue_1706.json");
    EXPECT_GT(ypos.min(), -2555); // make sure we dont get past the wall
    EXPECT_LE(ypos.min(), -2545); // but we should get right up against it
}

GAME_TEST(Issues, Issue1708) {
    // Collisions - Paralyzed Angel falling perpetually
    auto zPos = actorTapes.custom(7, [](const Actor &a) { return static_cast<int>(a.pos.z); });
    auto parTape = actorTapes.hasBuff(7, ACTOR_BUFF_PARALYZED);
    test.playTraceFromTestData("issue_1708.mm7", "issue_1708.json");
    EXPECT_EQ(parTape, tape(true, false)); // paralysed
    EXPECT_EQ(zPos.max(), zPos.front()); // highest position at the start
    EXPECT_LT(zPos.size(), 5); // no bobbling around
}

GAME_TEST(Issues, Issue1710) {
    // Fall damage indoors
    auto health = tapes.totalHp();
    auto expressionTape = charTapes.portrait(2);
    auto zpos = tapes.custom([]() { return static_cast<int>(pParty->pos.z); });
    auto noFallDamageTape = tapes.config(engine->config->gameplay.NoIndoorFallDamage);
    test.playTraceFromTestData("issue_1710.mm7", "issue_1710.json");
    EXPECT_EQ(noFallDamageTape, tape(false)); // Fall damage was actually possible
    EXPECT_LT(health.back(), health.front()); // party has taken damage from fall
    EXPECT_EQ(uCurrentlyLoadedLevelType, LEVEL_INDOOR);
    EXPECT_CONTAINS(expressionTape, PORTRAIT_FEAR);
    EXPECT_GT(zpos.max(), zpos.min() + 1000);
}

GAME_TEST(Issues, Issue1716) {
    // Status protections not working
    auto specialAttack = tapes.specialAttacks();
    auto pmCountTape = tapes.custom([]() { return pParty->pPartyBuffs[PARTY_BUFF_PROTECTION_FROM_MAGIC].power; });
    test.playTraceFromTestData("issue_1716.mm7", "issue_1716.json");
    EXPECT_CONTAINS(specialAttack.flatten(), SPECIAL_ATTACK_PARALYZED); // Paralysis attacks were made
    int paraCount = std::ranges::count_if(pParty->pCharacters, &Character::IsParalyzed);
    EXPECT_EQ(paraCount, 0); // No one ended up paralysed
    EXPECT_LT(pmCountTape.back(), pmCountTape.front()); // PM saved us
}

GAME_TEST(Issues, Issue1717) {
    // The status bar showed the damage from Immolation as a hit by the first character, whoever had cast it.
    auto statusBarTape = tapes.statusBar();
    auto casterTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_IMMOLATION].caster; });
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true); // The peasant has to be the only target.
    game.startNewGame();
    test.startTaping();
    engine->config->debug.NoActors.setValue(false);
    int peasantId = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_DUMMY | SPAWN_FRIENDLY)->id;
    auto hpTape = actorTapes.hp(peasantId);
    game.castSpell(3, SPELL_FIRE_IMMOLATION);
    game.tick(100); // Immolation burns once in five minutes.
    EXPECT_EQ(casterTape, tape(-1, 3)); // The fourth character's Immolation.
    EXPECT_LT(hpTape.delta(), 0); // Immolation burned the peasant.

    std::regex regex("Immolation deals [0-9]+ damage to 1 target\\(s\\)"); // With the bug it was "Zoltan inflicts 33 points killing Peasant".
    EXPECT_CONTAINS(statusBarTape, [&](const std::string &message) { return std::regex_match(message, regex); });
}

GAME_TEST(Issues, Issue1718) {
    // Roland's cage in Colony Zod handed over another key on every click.
    auto keyTape = tapes.totalItemCount(ITEM_COLONY_ZOD_KEY);
    auto bitTape = tapes.questBit(QBIT_TALKED_TO_ROLAND);
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(-10986, 8576, 1728), 180); // On the ledge east of the hanging cage, facing it.
    test.startTaping();
    for (int click = 0; click < 2; click++) {
        game.pointMouseAtDecoration(1); // Roland's cage.
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick(3);
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    EXPECT_EQ(keyTape, tape(0, 1));
    EXPECT_EQ(bitTape, tape(false, true));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_NPC_DIALOGUE, SCREEN_GAME, SCREEN_NPC_DIALOGUE, SCREEN_GAME)); // Roland speaks on every click.
}

GAME_TEST(Issues, Issue1718b) {
    // Roland was back in his cage in Colony Zod once the party came back to the map, because a decoration's sprite
    // isn't saved. Without a save of the map in between, as after a refill, the cage's faces were back too.
    auto mapTape = tapes.map();
    game.startNewGame();
    Vec3f emeraldIsland = pParty->pos;
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(-10986, 8576, 1728), 180);
    test.startTaping();
    game.pointMouseAtDecoration(1); // Roland's cage.
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(3);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.teleportTo(MAP_EMERALD_ISLAND, emeraldIsland, 0);
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(-10986, 8576, 1728), 180);

    EXPECT_EQ(mapTape, tape(MAP_COLONY_ZOD, MAP_EMERALD_ISLAND, MAP_COLONY_ZOD));
    EXPECT_EQ(pDecorationTable->decoration(pLevelDecorations[1].uDecorationDescID)->internalName, "dec05"); // The empty cage.
    for (const BLVFace &face : pIndoor->faces)
        if (face.cogNumber == 1) // The cage.
            EXPECT_TRUE((face.attributes & FACE_IsInvisible) && (face.attributes & FACE_ETHEREAL));
}

GAME_TEST(Issues, Issue1720) {
    // Grandmaster axe hits never halved the target's armor. The hit roll checked the debuff, but nothing applied it.
    // A master axe must not halve anything.
    for (Mastery mastery : {MASTERY_GRANDMASTER, MASTERY_MASTER}) {
        SCOPED_TRACE(fmt::format("mastery={}", std::to_underlying(mastery)));
        test.prepareForNextTest();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        prepareForBattleTest({{CLASS_RANGER_LORD, RACE_GOBLIN}});
        engine->config->debug.NoActors.setValue(false);

        Character &char0 = pParty->pCharacters[0];
        char0.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BATTLE_AXE));
        char0.setSkillValue(SKILL_AXE, CombinedSkillValue(60, mastery)); // Every grandmaster hit procs on a dummy, which never resists.

        auto halvedTape = actorTapes.hasBuff(0, ACTOR_BUFF_HALVED_ARMOR);
        auto statusTape = tapes.statusBar();
        auto hpTape = actorTapes.hp(0);
        Actor *target = game.spawnMonster(pParty->pos + Vec3f(0, 300, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
        ASSERT_TRUE(target->CanBeDamaged());
        for (int i = 0; i < 30 && !target->buffs[ACTOR_BUFF_HALVED_ARMOR].Active() && target->CanBeDamaged(); i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_A);
            game.tick(5);
        }
        test.stopTaping();

        EXPECT_LT(hpTape.delta(), 0); // Hits landed.
        std::string halvedMessage = fmt::format("{} halves armor of {}", char0.name, target->GetDisplayName());
        if (mastery == MASTERY_GRANDMASTER) {
            EXPECT_EQ(halvedTape, tape(false, true));
            EXPECT_CONTAINS(statusTape, halvedMessage);
        } else {
            EXPECT_EQ(halvedTape, tape(false));
            EXPECT_MISSES(statusTape, halvedMessage);
        }
    }
}

GAME_TEST(Issues, Issue1724) {
    // Enemies killed by immolation in turn based mode come back alive
    auto statusBar = tapes.statusBar();
    auto partyXP = tapes.totalExperience();
    auto tbState = tapes.turnBasedMode();
    auto zombieActor = tapes.custom([]() {return std::ranges::count_if(pActors, [](const Actor &act) { return (act.hp < 1) && act.CanAct(); }); } );
    test.playTraceFromTestData("issue_1724.mm7", "issue_1724.json");
    EXPECT_GT(statusBar.filter([](const auto &s) { return s.starts_with("Immolation deals"); }).size(), 0); // test for immolation message.
    EXPECT_GT(partyXP.back(), partyXP.front());
    EXPECT_EQ(tbState.back(), true);
    EXPECT_EQ(zombieActor.max(), 0);
}

GAME_TEST(Issues, Issue1725) {
    // Finishing Strike the Devils quest on dark path glitches out game menus
    auto screenTape = tapes.screen();
    auto textTape = tapes.allGUIWindowsText();
    auto finishedTape = tapes.questBit(QBIT_XENOFEX_QUEST_FINISHED);
    auto activeTape = tapes.questBit(QBIT_XENOFEX_DARK_ACTIVE);
    test.playTraceFromTestData("issue_1725.mm7", "issue_1725.json");
    EXPECT_EQ(screenTape.back(), SCREEN_HOUSE); // Make sure we end up back in the throne room
    EXPECT_GT(textTape.flatten().filter([](const auto &s) { return s.starts_with("THAT WAS AWESOME!"); }).size(), 0);
    EXPECT_CONTAINS(textTape.flatten(), "Exit Building"); // And can exit it
    EXPECT_EQ(finishedTape, tape(false, true));
    EXPECT_EQ(activeTape, tape(true, false));
}

GAME_TEST(Issues, Issue1726) {
    // Blaster trainers do not check requirements and crash the game
    auto textTape = tapes.allGUIWindowsText();
    test.playTraceFromTestData("issue_1726.mm7", "issue_1726.json");
    int GMcount = std::ranges::count_if(pParty->pCharacters, [](const Character &ch) { return ch.getActualSkillValue(SKILL_BLASTER).mastery() == MASTERY_GRANDMASTER; });
    EXPECT_EQ(GMcount, 0); // no one ends up grand master
    EXPECT_GT(textTape.flatten().filter([](const auto& s) { return s.starts_with("Your skills improve!  If your Skill with the Blaster"); }).size(), 0); // blaster requirements shown
    EXPECT_CONTAINS(textTape.flatten(), "You don't meet the requirements, and cannot be taught until you do."); // but we dont meet them
}

GAME_TEST(Issues, Issue1786) {
    // Casting a quick spell that's not in spellbook asserts
    auto sprites = tapes.sprites();
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[3].uQuickSpell = SPELL_FIRE_FIRE_BOLT;
    EXPECT_FALSE(pParty->pCharacters[3].bHaveSpell[SPELL_FIRE_FIRE_BOLT]);

    engine->config->debug.AllMagic.setValue(true);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // Select char 4.
    game.tick();
    EXPECT_EQ(pParty->activeCharacterIndex(), 3);

    game.pressAndReleaseKey(PlatformKey::KEY_S); // Quick cast fire bolt.
    game.tick(2);
    EXPECT_CONTAINS(sprites.back(), SPRITE_SPELL_FIRE_FIRE_BOLT);

    while (pParty->activeCharacterIndex() != 3) {
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
        game.tick();
    }

    engine->config->debug.AllMagic.setValue(false);
    game.pressAndReleaseKey(PlatformKey::KEY_S); // Try to quick cast fire bolt.
    game.tick(2);
    EXPECT_MISSES(sprites.back(), SPRITE_SPELL_FIRE_FIRE_BOLT);
}

// 1800

GAME_TEST(Issues, Issue1807) {
    // Opening the Arcomage menu in a tavern without a deck asserted.
    auto deckTape = tapes.hasItem(ITEM_QUEST_ARCOMAGE_DECK);
    auto houseTape = tapes.house();
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House, Harmondale's tavern.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc0"); // Corbie, the innkeeper.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option3"); // Play Arcomage.
    game.tick();
    EXPECT_EQ(deckTape, tape(false)); // No deck.
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_TAVERN_HARMONDALE)); // We've visited the Harmondale tavern.
    EXPECT_CONTAINS(textTape.flatten(), "Victory Conditions"); // We've seen the Arcomage dialog.
    EXPECT_MISSES(textTape.flatten(), "Play"); // But there was no "Play" option.
}

GAME_TEST(Issues, Issue1808) {
    // The vase stayed in the inventory after the Rogue promotion.
    auto activeCharTape = tapes.activeCharacterIndex();
    auto classTape = charTapes.clazz(1);
    auto vaseTape = charTapes.hasItem(2, ITEM_QUEST_VASE);
    auto vasesTape = tapes.totalItemCount(ITEM_QUEST_VASE);
    auto goldTape = tapes.gold();
    game.startNewGame();
    pParty->pCharacters[2].inventory.add(Item(ITEM_QUEST_VASE)); // Neither the active character nor the fourth, whom Lasker's script targets when it takes the vase.
    test.startTaping();
    game.teleportTo(MAP_ERATHIAN_SEWERS, Vec3f(735, 14848, 0), 0); // In front of William Lasker's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Rogue, he asks for the vase.
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Rogue again, he takes it.
    game.tick();
    EXPECT_EQ(activeCharTape, tape(0)); // First character was active.
    EXPECT_EQ(vaseTape, tape(true, false)); // Vase was taken from 3rd char.
    EXPECT_EQ(vasesTape, tape(1, 0)); // And it was the only vase we had.
    EXPECT_EQ(classTape, tape(CLASS_THIEF, CLASS_ROGUE)); // 2nd char was promoted.
    EXPECT_EQ(goldTape.delta(), +5000); // Quest reward, paid after he takes the vase.
}

GAME_TEST(Issues, Issue1831) {
    // Walking past a closed door revealed the rooms behind it on the map.
    auto sectorsTape = tapes.custom(&revealedSectors);
    auto atDoorTape = tapes.custom([] { return pParty->pos.x > -7776 && pParty->pos.x < -7520; }); // The doorway's two sides.
    engine->config->debug.NoActors.setValue(true); // A monster would step in the party's way.
    game.startNewGame();
    game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-6800, -475, 0), 180); // Next to a corridor's wall, looking along it. The door is on the screen.
    test.startTaping();
    game.pressKey(PlatformKey::KEY_UP); // Walk along the wall.
    game.tick(15);

    EXPECT_EQ(atDoorTape, tape(false, true, false)); // Walked past the door.
    EXPECT_EQ(sectorsTape, tape(std::set{30, 31})); // The corridor and the room at its end. Behind the door are 58 and 32.
}

GAME_TEST(Issues, Issue1849) {
    // Loading a save in front of a closed door revealed the rooms behind it on the map, because the door was open in
    // the first frame.
    auto sectorsTape = tapes.custom(&revealedSectors);
    game.startNewGame();
    game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-7650, -250, 0), 270); // In front of the closed door.
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
    game.skipLoadingScreen();
    test.startTaping();
    game.tick();

    EXPECT_EQ(sectorsTape, tape(std::set{31})); // The corridor. Behind the door are 58 and 32.
}

GAME_TEST(Issues, Issue1851a) {
    // Collisions: stair climbing - hall of the pit - using catch all
    auto zPos = tapes.custom([]() { return static_cast<int>(pParty->pos.z); });
    auto jumpTape = tapes.custom([]() { return !!(pParty->uFlags & PARTY_FLAG_JUMPING); });
    test.playTraceFromTestData("issue_1851a.mm7", "issue_1851a.json");
    EXPECT_LT(zPos.front(), -190);
    EXPECT_GE(zPos.back(), 0);
    EXPECT_MISSES(jumpTape, true);
}

GAME_TEST(Issues, Issue1851b) {
    // Collisions: stair climbing - castle gloaming - using face exclusion
    auto zPos = tapes.custom([]() { return static_cast<int>(pParty->pos.z); });
    auto jumpTape = tapes.custom([]() { return !!(pParty->uFlags & PARTY_FLAG_JUMPING); });
    test.playTraceFromTestData("issue_1851b.mm7", "issue_1851b.json");
    EXPECT_LT(zPos.front(), -90);
    EXPECT_GT(zPos.back(), 525);
    EXPECT_MISSES(jumpTape, true);
}

GAME_TEST(Issues, Issue1837) {
    // Checking if we still fall down from the sky in Barrow Downs
    test.playTraceFromTestData("issue_1837.mm7", "issue_1837.json");
    EXPECT_FLOAT_EQ(pParty->pos.z, 1.0f);
}

GAME_TEST(Issues, Issue1869) {
    // Face overflow in Tunnels to Eeofol
    auto faceCount = tapes.custom([]() { return pBspRenderer->num_faces; });
    test.playTraceFromTestData("issue_1869.mm7", "issue_1869.json");
    EXPECT_EQ(engine->_currentLoadedMapId, MAP_TUNNELS_TO_EEOFOL);
    EXPECT_LT(faceCount.max(), 1400);
}

GAME_TEST(Issues, Issue1898) {
    // Doors in School of Sorcery hurt all party members instead of the active one
    auto totalHealth = tapes.totalHp();
    auto charHealth = charTapes.hp(0);
    test.playTraceFromTestData("issue_1898.mm7", "issue_1898.json");
    EXPECT_EQ(engine->_currentLoadedMapId, MAP_SCHOOL_OF_SORCERY);
    EXPECT_LT(totalHealth.delta(), 0);
    EXPECT_EQ(charHealth.delta(), totalHealth.delta()); // all health lost from one character
}

GAME_TEST(Issues, Issue1890) {
    // Leaving the Mercenary Guild, the party landed inside the first step of the stairs in Tatalia instead of on top of it.
    // Stuck in the step, it was held back when walking forward.
    test.prepareForNextTest(125, RANDOM_ENGINE_MERSENNE_TWISTER); // 125 ms is exactly 16 game ticks, every frame moves the party equally.
    auto yTape = tapes.custom([] { return std::pair(pParty->GetPlayingTime(), pParty->pos.y); }); // Playing time makes every frame a new tape value.
    auto zTape = tapes.custom([] { return static_cast<int>(pParty->pos.z); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_MERCENARY_GUILD, Vec3f(896, 2700, 1), 270); // Facing the exit door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Transition_Yes");
    game.tick();
    game.skipLoadingScreen();
    test.startTaping();
    game.tick(); // Tape the arrival spot, so the first step is measured from it.
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(10);
    game.releaseKey(PlatformKey::KEY_UP);
    auto steps = yTape.map([](const auto &entry) { return entry.second; }).reverse().adjacentDeltas(); // Forward is -y here.
    EXPECT_EQ(zTape.front(), 3088); // Arrived on top of the first step.
    EXPECT_LT(zTape.adjacentDeltas().max(), 0); // Only goes down. A party stuck in the step gets pushed up and out of it by collisions.
    EXPECT_EQ(steps.min(), steps.max()); // The party moves the same distance every frame.
}

// 1900

GAME_TEST(Issues, Issue1910) {
    // Insane condition doesn't affect character attributes when there is Weak condition.
    // We test this for both vanilla & grayface condition priorities.
    for (bool useAlternativePriorities : {true, false}) {
        test.prepareForNextTest();
        engine->config->gameplay.AlternativeConditionPriorities.setValue(useAlternativePriorities);

        auto intTape = charTapes.stat(0, ATTRIBUTE_INTELLIGENCE);
        auto strTape = charTapes.stat(0, ATTRIBUTE_MIGHT);

        game.startNewGame();
        test.startTaping();
        game.tick();
        pParty->pCharacters[0].SetCondition(CONDITION_WEAK, 0);
        pParty->pCharacters[0].SetCondition(CONDITION_INSANE, 0);
        game.tick();

        EXPECT_EQ(intTape, tape(5, 0)); // Int -90% b/c insane.
        EXPECT_EQ(strTape, tape(30, 60)); // Str +100% b/c insane.
    }
}

GAME_TEST(Issues, Issue1911) {
    // Unarmed attack bonus is not applied when Monk is unarmed, but applied when wearing a staff.
    game.startNewGame();
    EXPECT_TRUE(pParty->pCharacters[0].IsUnarmed());

    pParty->pCharacters[0].pActiveSkills[SKILL_UNARMED] = CombinedSkillValue(1, MASTERY_NOVICE);
    EXPECT_EQ(pParty->pCharacters[0].GetActualAttack(true), 1);

    pParty->pCharacters[0].pActiveSkills[SKILL_UNARMED] = CombinedSkillValue(4, MASTERY_NOVICE);
    EXPECT_EQ(pParty->pCharacters[0].GetActualAttack(true), 4);

    // Equip staff.
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_STAFF));
    pParty->pCharacters[0].pActiveSkills[SKILL_STAFF] = CombinedSkillValue(1, MASTERY_NOVICE);
    EXPECT_EQ(pParty->pCharacters[0].GetActualAttack(true), 1); // +1 from staff skill.

    // Check that master staff is not affected by unarmed.
    pParty->pCharacters[0].pActiveSkills[SKILL_STAFF] = CombinedSkillValue(7, MASTERY_MASTER);
    EXPECT_EQ(pParty->pCharacters[0].GetActualAttack(true), 7); // +7 from staff skill.

    // Check that GM staff works with unarmed.
    pParty->pCharacters[0].pActiveSkills[SKILL_STAFF] = CombinedSkillValue(10, MASTERY_GRANDMASTER);
    EXPECT_EQ(pParty->pCharacters[0].GetActualAttack(true), 14); // +10 from staff, +4 from unarmed.
}

GAME_TEST(Issues, Issue1912) {
    // Trading a Red Potion for a Wealthy Hat didn't remove the potion from the inventory.
    auto potionTape = charTapes.haveItem(ITEM_POTION_CURE_WOUNDS);
    auto hatTape = charTapes.haveItem(ITEM_QUEST_WEALTHY_HAT);
    auto activeCharTape = tapes.activeCharacterIndex();
    game.startNewGame();
    pParty->pCharacters[1].inventory.add(Item(ITEM_POTION_CURE_WOUNDS));
    pParty->pCharacters[3].inventory.add(Item(ITEM_POTION_CURE_WOUNDS));
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(10928, 13896, 885), 90); // In front of Brent Filiant.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // Potion for a Hat?
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // Trade Potion for Hat.
    game.tick();
    game.pressGuiButton("Game_Character1"); // The hat is in hand, pass it to the 1st character.
    game.tick();
    EXPECT_EQ(activeCharTape, tape(0)); // First char was talking.
    EXPECT_EQ(potionTape, tape({false, true, false, true}, {false, false, false, true})); // But 2nd and 4th chars had a potion each, and only one was taken.
    EXPECT_EQ(hatTape, tape({false, false, false, false}, {true, false, false, false})); // We passed the hat to the 1st char.
}

GAME_TEST(Issues, Issue1925) {
    // Test for wand behaviour.
    for (bool wandsDisappear : {true, false}) {
        test.prepareForNextTest();
        engine->config->gameplay.DestroyDischargedWands.setValue(wandsDisappear);

        auto wandTape = tapes.hasItem(ITEM_WAND_OF_FIRE);
        auto spritesTape = tapes.sprites();

        game.startNewGame();
        test.startTaping();
        game.tick();

        // Equip wand.
        Item wand;
        wand.itemId = ITEM_WAND_OF_FIRE;
        wand.numCharges = wand.maxCharges = 1;
        pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, wand);
        game.tick();

        // Attack.
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick(2);

        EXPECT_EQ(wandTape, wandsDisappear ? tape(false, true, false) : tape(false, true));
        if (!wandsDisappear) {
            InventoryConstEntry dischargedWand = pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND);
            ASSERT_TRUE(!!dischargedWand);
            EXPECT_EQ(dischargedWand->itemId, ITEM_WAND_OF_FIRE);
            EXPECT_EQ(dischargedWand->numCharges, 0);
            EXPECT_EQ(dischargedWand->maxCharges, 1);
        }
        EXPECT_CONTAINS(spritesTape.flatten(), SPRITE_SPELL_FIRE_FIRE_BOLT);
    }
}

GAME_TEST(Issues, Issue1927) {
    // Having bow equipped increases ranged attack bonus with wands
    test.prepareForNextTest();
    auto rangeAttackTape = tapes.custom([] { return pParty->pCharacters[0].GetRangedAttack(); });
    game.startNewGame();
    test.startTaping();
    game.tick();

    // Equip a bow
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_BOW, Item(ITEM_GRIFFIN_BOW));
    game.tick();

    // Equip wand.
    Item wand;
    wand.itemId = ITEM_ALACORN_WAND_OF_FIREBALLS;
    wand.numCharges = wand.maxCharges = 30;
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, wand);
    game.tick();

    EXPECT_EQ(rangeAttackTape.size(), 3); // nothing, bow, bow and wand
    EXPECT_EQ(rangeAttackTape.front(), rangeAttackTape.back()); // range bonus between nothing equipped and wand should be the same
    EXPECT_EQ(rangeAttackTape.back(), pParty->pCharacters[0].GetActualAttack(false)); // should match melee
}

GAME_TEST(Prs, Pr1934) {
    // Should be able to generate standard enchantments with +25 bonus.
    Item item;
    int maxStrength = 0;
    for (int i = 0; i < 100; i++) {
        pItemTable->generateItem(ITEM_TREASURE_LEVEL_6, RANDOM_ITEM_RING, &item);
        if (item.standardEnchantment)
            maxStrength = std::max(maxStrength, item.standardEnchantmentStrength);
    }

    EXPECT_EQ(maxStrength, 25);
}

GAME_TEST(Issues, Issue1947) {
    // Wand is generated with 0 charges in Tatalia.
    // The wand in question does in fact have 0 charges in the data files, and NWC never wrote the code to post-process
    // it on load like they did for wands in chests or wands carried by monsters. So we fixed that.
    auto mapTape = tapes.map();
    game.startNewGame();
    test.startTaping();
    engine->config->debug.TownPortal.setValue(true);
    engine->config->debug.AllMagic.setValue(true);

    game.castSpell(0, SPELL_WATER_TOWN_PORTAL);
    game.tick(2);
    game.pressGuiButton("TownPortalBook_Marker10"); // Tatalia.
    game.tick();
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_TATALIA));
    EXPECT_EQ(pSpriteObjects[4].containing_item.itemId, ITEM_ALACORN_WAND_OF_FIREBALLS);
    EXPECT_GT(pSpriteObjects[4].containing_item.numCharges, 0);
    EXPECT_GT(pSpriteObjects[4].containing_item.maxCharges, 0);
}

GAME_TEST(Prs, Pr1953) {
    // Items were duplicated when trying to wear armor on top of existing armor.
    game.startNewGame();

    Character &char0 = pParty->pCharacters[0];
    char0.inventory.clear();
    char0.inventory.add(Item(ITEM_LEATHER_ARMOR));
    char0.inventory.equip(ITEM_SLOT_ARMOUR, Item(ITEM_ROYAL_LEATHER));

    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, 20, 20); // Pick up leather armor.
    game.tick();
    EXPECT_EQ(pParty->pPickedItem.itemId, ITEM_LEATHER_ARMOR);
    EXPECT_EQ(char0.inventory.size(), 1);
    game.pressAndReleaseButton(BUTTON_LEFT, 600, 60); // Wear it, replacing royal leather that's worn.
    game.tick();
    EXPECT_EQ(pParty->pPickedItem.itemId, ITEM_ROYAL_LEATHER);
    EXPECT_EQ(char0.inventory.size(), 1);
    ASSERT_FALSE(char0.inventory.entry(Pointi(0, 0)));
    ASSERT_TRUE(char0.inventory.entry(ITEM_SLOT_ARMOUR));
    EXPECT_EQ(char0.inventory.entry(ITEM_SLOT_ARMOUR)->itemId, ITEM_LEATHER_ARMOR);
}

GAME_TEST(Issues, Issue1956) {
    // Standing still in the Land of the Giants crashed the game. A piece of loot rolled down a slope there, got stuck
    // on a decoration and gained speed without end.
    auto topSpeedTape = tapes.custom([] {
        float result = 0;
        for (const SpriteObject &sprite : pSpriteObjects)
            if (sprite.uObjectDescID != 0)
                result = std::max(result, sprite.vVelocity.length());
        return result;
    });
    auto inBoundsTape = tapes.custom([] {
        const BBoxf limitBox = BBoxf::cubic(Vec3f(), 32768.0f);
        return std::ranges::all_of(pSpriteObjects, [&](const Vec3f &pos) { return limitBox.contains(pos); }, &SpriteObject::vPosition);
    });
    game.startNewGame();
    game.teleportTo(MAP_LAND_OF_THE_GIANTS, Vec3f(20890, -3119, 1), 157); // Where the Tunnels to Eeofol lead out.
    game.goToGame(); // Close the dialogue with Archibald Ironfist that a new party gets on arrival.
    test.startTaping();
    game.tick(250); // The loot is at rest after 20 seconds. With the bug it was still gaining speed then.
    EXPECT_GT(topSpeedTape.max(), 1000.0f); // The loot rolled down the slopes.
    EXPECT_EQ(topSpeedTape.back(), 0.0f); // And came to rest.
    EXPECT_EQ(inBoundsTape, tape(true)); // All of it stayed in bounds.
}

GAME_TEST(Issues, Issue1958) {
    // Assert failing when trying to claim an already claimed bounty.
    auto houseTape = tapes.house();
    auto textsTape = tapes.allGUIWindowsText();
    auto goldTape = tapes.gold();
    game.startNewGame();
    HouseId house = HOUSE_TOWN_HALL_HARMONDALE;
    pParty->monster_id_for_hunting[house] = MONSTER_WIGHT_A;
    pParty->monster_for_hunting_killed[house] = true;
    pParty->PartyTimes.bountyHuntNextGenTime[house] = pParty->GetPlayingTime() + Duration::fromMonths(1);
    test.startTaping();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90); // In front of the door of Harmondale's town hall.
    for (int i = 0; i < 2; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option0"); // Bounty Hunt.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the topic.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the town hall.
        game.tick();
    }
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, house, HOUSE_INVALID, house, HOUSE_INVALID));
    EXPECT_CONTAINS(textsTape.flatten(), [](std::string_view s) { return s.contains("Congratulations on defeating the"); }); // Bounty message.
    EXPECT_CONTAINS(textsTape.flatten(), [](std::string_view s) { return s.contains("Someone has already claimed the bounty"); }); // Bounty already claimed message.
    EXPECT_EQ(goldTape, tape(200, 1600)); // We got the bounty.
}

GAME_TEST(Issues, Issue1959) {
    // Sparks are off-center.
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();

    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(12552, 2000, 1), 90); // In front of the bridge.

    for (int i = 0; i < 4; i++) {
        game.castSpell(i, SPELL_AIR_SPARKS);
        game.tick(30); // Wait for the sparks to settle.

        std::vector<float> angles;
        for (const SpriteObject &sprite : pSpriteObjects)
            if (sprite.spriteId == SPRITE_SPELL_AIR_SPARKS)
                angles.push_back(std::atan2(sprite.vPosition.y - pParty->pos.y, sprite.vPosition.x - pParty->pos.x) / M_PI * 180);
        ASSERT_EQ(angles.size(), 9);
        EXPECT_TRUE(std::ranges::is_sorted(angles));
        EXPECT_GT(angles.front(), 90 - 40);
        EXPECT_LT(angles.front(), 90 + 40);

        // Allow 2 degrees jitter, used to be up to 10 degrees before.
        float cone = angles.back() - angles.front();
        float dir = (angles.front() + angles.back()) / 2;
        EXPECT_GT(cone, 60 - 2);
        EXPECT_LT(cone, 60 + 2);
        EXPECT_GT(dir, 90 - 2);
        EXPECT_LT(dir, 90 + 2);

        game.tick(10); // Wait a bit so that when the next salvo settles, the current one would disappear.
    }
}

GAME_TEST(Issues, Issue1961) {
    // Enchant Item costs no SP.
    auto manaTape = charTapes.mp(3);
    game.startNewGame();
    test.startTaping();

    // Prepare an item to enchant.
    pParty->pCharacters[3].inventory.clear();
    const Item &chainmail = *pParty->pCharacters[3].inventory.add(Pointi(0, 0), Item(ITEM_GOLDEN_CHAIN_MAIL));
    EXPECT_EQ(chainmail.itemId, ITEM_GOLDEN_CHAIN_MAIL);

    // Learn enchant item.
    pParty->pCharacters[3].pActiveSkills[SKILL_WATER] = CombinedSkillValue(10, MASTERY_GRANDMASTER);
    pParty->pCharacters[3].bHaveSpell[SPELL_WATER_ENCHANT_ITEM] = true;

    game.castSpell(3, SPELL_WATER_ENCHANT_ITEM);
    game.tick(1);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30);
    game.tick(1); // Don't wait out the animation.

    EXPECT_EQ(manaTape.delta(), -15);
    EXPECT_TRUE(chainmail.standardEnchantment || chainmail.specialEnchantment != ITEM_ENCHANTMENT_NULL);
}

GAME_TEST(Issues, Issue1966) {
    // Armageddon crashed the game when one of its rocks hit a monster.
    auto spritesTape = tapes.sprites();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    for (int x : {-500, 0, 500})
        game.spawnMonster(pParty->pos + Vec3f(x, 700, 0), MONSTER_DRAGON_A, SPAWN_DUMMY); // Big enough for the rocks to hit.
    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(20); // Rocks fly up all around the party, and some of them hit the dragons.

    // Should have had a bunch of rocks in the air at some point due to Armageddon.
    EXPECT_GT(spritesTape.map([] (auto &&sprites) { return sprites.count(SPRITE_SPELL_EARTH_ROCK_BLAST); }).max(), 100);

    // Rocks turn into impacts when they hit a monster or the party, or 6 seconds after the cast, which is longer than
    // this test runs. The impact's splash damage then triggered the assertion, because the rocks have no caster.
    EXPECT_CONTAINS(spritesTape.flatten(), SPRITE_SPELL_EARTH_ROCK_BLAST_IMPACT);
}

GAME_TEST(Issues, Issue1972) {
    // Enemy AI meteor shower had a bad meteor distribution due to loop var overwrite.
    auto spritesTape = tapes.sprites();
    auto mapTape = tapes.map();
    auto hpTape = tapes.totalHp();
    test.playTraceFromTestData("issue_1972.mm7", "issue_1972.json", TRACE_PLAYBACK_SKIP_RANDOM_CHECKS);
    EXPECT_EQ(mapTape, tape(MAP_LAND_OF_THE_GIANTS));
    int meteorCount = spritesTape.map([] (auto &&sprites) { return sprites.count(SPRITE_SPELL_FIRE_METEOR_SHOWER); }).max();
    EXPECT_EQ(meteorCount, 24); // 2x meteor shower cast at master. Might change to 12 on retrace.
    EXPECT_LE(hpTape.delta(), -700); // Party should have received some damage. Checking this b/c retracing might break smth.
}

GAME_TEST(Issues, Issue1973) {
    // We have saves with item enchanted with ATTRIBUTE_LEVEL enchantment, which is outside the enchantable range.
    Item_MM7 itemMm7 = {};
    itemMm7.itemId = std::to_underlying(ITEM_ANGELS_RING);
    itemMm7.standardEnchantmentOrPotionPower = std::to_underlying(ATTRIBUTE_LEVEL) + 1;

    Item item = {};
    reconstruct(itemMm7, &item);
    EXPECT_EQ(item.standardEnchantment, std::nullopt);
    EXPECT_EQ(item.GetIdentifiedName(), "Angel's Ring"); // This call used to assert.
}

GAME_TEST(Issues, Issue1974) {
    // Monsters can climb vertical walls where in MM7 they could not
    test.playTraceFromTestData("issue_1974.mm7", "issue_1974.json");
    // Make sure all the monsters have stayed below
    constexpr std::array<int, 12> monsterIds = { 0, 31, 32, 33, 48, 49, 50, 51, 52, 53, 54, 55 };
    for (auto ids : monsterIds)
        EXPECT_LT(pActors[ids].pos.z, -1375);
}

GAME_TEST(Issues, Issue1977) {
    // Mixing a potion of Water Resistance ended in an explosion.
    auto resultTape = tapes.totalItemCount(ITEM_POTION_WATER_RESISTANCE);
    auto component1Tape = tapes.totalItemCount(ITEM_POTION_SHIELD);
    auto component2Tape = tapes.totalItemCount(ITEM_POTION_HARDEN_ITEM);
    auto hpTape = charTapes.hp(3);
    game.startNewGame();
    pParty->pCharacters[3].setSkillValue(SKILL_ALCHEMY, CombinedSkillValue(7, MASTERY_MASTER)); // A white potion blows up on anyone below master.
    pParty->pCharacters[3].inventory.clear();
    pParty->pCharacters[3].inventory.add(Pointi(0, 0), Item(ITEM_POTION_HARDEN_ITEM));
    pParty->pCharacters[3].inventory.add(Pointi(1, 0), Item(ITEM_POTION_SHIELD));
    test.startTaping();
    game.goToInventory(3);
    game.pressAndReleaseButton(BUTTON_LEFT, 62, 33); // Pick up the shield potion.
    game.tick();
    game.pressButton(BUTTON_RIGHT, 30, 33); // Pour it into the harden item potion.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.goToGame(); // Time stands still in the inventory.
    game.tick(10); // A delayed explosion would go off by now.
    EXPECT_EQ(resultTape, tape(0, 1));     // Got a white potion
    EXPECT_EQ(component1Tape, tape(1, 0)); // Used up components
    EXPECT_EQ(component2Tape, tape(1, 0));
    EXPECT_EQ(hpTape.delta(), 0); // No explosion.
}

GAME_TEST(Issues, Issue1983) {
    // Recipes could be sold at magic shops.
    auto bodyRecipeTape = tapes.hasItem(ITEM_RECIPE_BODY_RESISTANCE);
    auto rejuvenationRecipeTape = tapes.hasItem(ITEM_RECIPE_REJUVENATION);
    auto waterRecipeTape = tapes.hasItem(ITEM_RECIPE_WATER_RESISTANCE);
    auto letterTape = tapes.hasItem(ITEM_MESSAGE_LETTER_FROM_MR_STANTLEY_2);
    auto bookTape = tapes.hasItem(ITEM_SPELLBOOK_LIGHT_BOLT);
    auto houseTape = tapes.house();
    auto goldTape = tapes.gold();
    auto soundsTape = tapes.sounds();
    auto textsTape = tapes.allGUIWindowsText();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    std::array items = {ITEM_RECIPE_BODY_RESISTANCE, ITEM_RECIPE_REJUVENATION, ITEM_RECIPE_WATER_RESISTANCE,
                        ITEM_MESSAGE_LETTER_FROM_MR_STANTLEY_2, ITEM_SPELLBOOK_LIGHT_BOLT};
    Character &alexis = pParty->pCharacters[3];
    alexis.inventory.clear();
    for (size_t i = 0; i < items.size(); i++) {
        Item item(items[i]);
        item.SetIdentified();
        alexis.inventory.add(Pointi(2 * i, 0), item);
    }
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(3960, 9932, 929), 90); // In front of the door of Emerald Enchantments.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // Alexis sells.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Sell.
    game.tick();
    for (size_t i = 0; i < items.size(); i++) {
        game.pressAndReleaseButton(BUTTON_LEFT, 30 + 64 * i, 33); // The middle of the item's first cell. The grid starts at (14, 17).
        game.tick();
        EXPECT_EQ(soundsTape.back(), tape(items[i] == ITEM_SPELLBOOK_LIGHT_BOLT ? SOUND_gold01 : SOUND_error)); // Tried to sell unsellable items, and sold the spellbook.
    }
    EXPECT_EQ(bodyRecipeTape, tape(true)); // The recipes should still be there.
    EXPECT_EQ(rejuvenationRecipeTape, tape(true));
    EXPECT_EQ(waterRecipeTape, tape(true));
    EXPECT_EQ(letterTape, tape(true)); // The letter should still be there
    EXPECT_EQ(bookTape, tape(true, false)); // The spellbook should be gone
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_MAGIC_SHOP_EMERALD_ISLAND));
    EXPECT_EQ(goldTape.delta(), 285); // Sold the spellbook

    // Merchant should have reacted properly to unsellable items.
    for (std::string_view name : {"Body Resistance Recipe", "Rejuvenation Recipe", "Water Resistance Recipe", "Letter from Mr. Stantley"})
        EXPECT_CONTAINS(textsTape.flatten(), fmt::format("I'm a simple Magician and that \f65523{}\f00000\n is beyond my meager knowledge.", name)); // The name is pale yellow, then a line break.
}

GAME_TEST(Issues, Issue1989) {
    // The game crashed when the party entered Wromthrax's Cave in turn-based mode with monsters nearby.
    auto turnBasedTape = tapes.turnBasedMode();
    auto monstersTape = actorTapes.monsterIds();
    game.startNewGame();
    game.teleportTo(MAP_TATALIA, Vec3f(-966, 21055, 2657), 45); // In front of Wromthrax's Cave.
    int trollId = game.spawnMonster(pParty->pos + Vec3f(-500, 0, 0), MONSTER_TROLL_A, SPAWN_DUMMY)->id;
    auto trollTape = tapes.custom([&] { // The map, and whether the troll is in the turn queue.
        return std::pair(engine->_currentLoadedMapId, std::ranges::contains(pTurnEngine->pQueue, Pid::actor(trollId), &TurnBased_QueueElem::uPackedID));
    });
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enter turn-based mode.
    game.tick(6); // The party's turn comes.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Asks whether to enter.
    game.tick();
    game.pressGuiButton("Transition_Yes"); // Enter the cave.
    game.tick();
    game.skipLoadingScreen();
    game.tick(10); // The round goes on without the monsters from outside.
    EXPECT_EQ(trollTape, tape(std::pair(MAP_TATALIA, false),
                              std::pair(MAP_TATALIA, true),
                              std::pair(MAP_WROMTHRAXS_CAVE, false))); // The troll stayed outside. With the bug it was still in the turn queue in the cave.
    EXPECT_EQ(turnBasedTape, tape(false, true));
    EXPECT_EQ(monstersTape.back(), tape(MONSTER_DRAGON_B)); // Here be dragon.
}

GAME_TEST(Issues, Issue1990) {
    // Test opening the Tularean Forest half-hidden chest, which generates a black potion.
    auto screenTape = tapes.screen();
    auto powerTape = tapes.custom([] {
        InventoryEntry entry = vChests[6].inventory.find(ITEM_POTION_PURE_MIGHT);
        return entry ? entry->potionPower : -1;
    });
    test.playTraceFromTestData("issue_1990.mm7", "issue_1990.json");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST)); // We have opened the chest.
    EXPECT_EQ(powerTape.front(), 0); // Potion power started as uninitialized.
    EXPECT_GE(powerTape.back(), 5);
    EXPECT_LT(powerTape.back(), 20); // Potion power ended as initialized to 5-19.
}

GAME_TEST(Issues, Issue1997) {
    // The Clerics of the Moon in the Temple of Baa crashed the game when they cast Spirit Lash. The map gives them that
    // spell, and the game replaces it with Bless.
    auto blessTape = actorTapes.countByBuff(ACTOR_BUFF_BLESS);
    engine->config->debug.NoDamage.setValue(true); // The clerics would kill a new party.
    game.startNewGame();
    game.teleportTo(MAP_TEMPLE_OF_BAA, Vec3f(357, 4134, -1664), 0); // In the same room as five of the clerics.
    test.startTaping();
    game.tick(1000); // The clerics mostly attack or cast Toxic Cloud, and cast Bless only now and then.
    EXPECT_EQ(blessTape.front(), 0);
    EXPECT_GT(blessTape.max(), 0); // Bless was cast at least once.
}

GAME_TEST(Issues, Issue1998) {
    // Repairing an unidentified item from the inventory also identified it, even with no identify skill at all, and it
    // played the failed identification speech instead of the repair one.
    for (bool canIdentify : {true, false}) {
        SCOPED_TRACE(canIdentify ? "can identify" : "cannot identify");
        test.prepareForNextTest();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();

        Character &character = pParty->pCharacters[0];
        CombinedSkillValue grandmaster(10, MASTERY_GRANDMASTER); // Always succeeds, for both skills.
        character.setSkillValue(SKILL_REPAIR, grandmaster);
        character.setSkillValue(SKILL_ITEM_ID, canIdentify ? grandmaster : CombinedSkillValue::none());
        Item armor(ITEM_LEATHER_ARMOR); // A fresh item is unidentified.
        armor.SetBroken();
        ASSERT_GT(pItemTable->items[armor.itemId].identifyAndRepairDifficulty, 0); // Zero-difficulty items identify on inspection.
        ASSERT_EQ(character.CanIdentify(armor), canIdentify);
        ASSERT_TRUE(character.CanRepair(armor));
        character.inventory.clear();
        character.inventory.add(Pointi(0, 0), armor);

        // Right-click the item in the inventory grid, the popup does the identification and the repair.
        auto portraitTape = charTapes.portrait(0);
        game.goToInventory(0);
        test.startTaping();
        game.pressButton(BUTTON_RIGHT, 30, 30);
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.tick();
        test.stopTaping();

        auto entry = character.inventory.entry(Pointi(0, 0));
        ASSERT_TRUE(entry);
        EXPECT_FALSE(entry->IsBroken());
        EXPECT_EQ(entry->IsIdentified(), canIdentify);
        EXPECT_CONTAINS(portraitTape, PORTRAIT_WIDE_SMILE); // Repair success portrait, it outranks the identification one.
    }
}
