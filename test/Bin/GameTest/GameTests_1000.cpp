#include <memory>
#include <string>
#include <unordered_set>
#include <vector>
#include <tuple>
#include <utility>

#include "Testing/Game/GameTest.h"

#include "GUI/GUIEnums.h"
#include "GUI/ProgramGui.h"
#include "GUI/Screens/BookScreen.h"
#include "GUI/Screens/GameScreen.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Widgets/StatusBar.h"
#include "GUI/Screens/HouseScreen.h"
#include "GUI/Screens/RestScreen.h"

#include "Engine/Tables/TextureFrameTable.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Image.h"
#include "Engine/AssetsManager.h"
#include "Engine/GUIDialogues.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Random/Random.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Media/Audio/AudioPlayer.h"

#include "Io/Mouse.h"

#include "Utility/Lambda.h"
#include "Utility/ScopeGuard.h"

#include "GameTestCommon.h"

static void hireBabyDragon() {
    pNPCStats->pNPCData[57].flags |= NPC_HIRED; // The index PartyHasDragon reads.
    pParty->CountHirelings();
}

static bool characterHasJar(int charIndex, int jarIndex) {
    for (InventoryEntry jar : pParty->pCharacters[charIndex].inventory.entries(ITEM_QUEST_LICH_JAR_FULL))
        if (jar->lichJarCharacterIndex == jarIndex)
            return true;
    return false;
}

static void prepareForShiftClickTest(EngineController &game, Skill school, SpellId quickSpell, int mana) {
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    Character &knight = pParty->pCharacters[0];
    knight.setSkillValue(school, CombinedSkillValue(1, MASTERY_NOVICE));
    if (quickSpell != SPELL_NONE)
        knight.bHaveSpell[quickSpell] = true;
    knight.uQuickSpell = quickSpell;
    knight.mana = mana;
    knight._some_attack_bonus = 100; // Melee hits almost always.
}

static void startGameWithCookHireling(EngineController &game) {
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pNPCStats->pNPCData[3].flags &= ~NPC_HIRED; // Dismiss Margaret the Docent, so that the cook is the only hireling.
    NPCData &cook = pParty->pHirelings[0];
    cook.name = "Cook";
    cook.profession = NPC_PROFESSION_COOK;
    cook.flags = NPC_HIRED;
}

// 1000

GAME_TEST(Issues, Issue1004) {
    // Collisions: Can walk right through the bridge on Emerald Isle
    auto xTape = tapes.custom([] { return pParty->pos.x; });
    test.playTraceFromTestData("issue_1004.mm7", "issue_1004.json");
    EXPECT_LT(xTape.max(), 12552 + 1);
}

GAME_TEST(Prs, Pr1005) {
    // Testing collisions - stairs should work. In this test case the party is walking onto a wooden paving in Tatalia.
    auto zTape = tapes.custom([] { return pParty->pos.z; });
    test.playTraceFromTestData("pr_1005.mm7", "pr_1005.json");
    EXPECT_EQ(zTape.frontBack(), tape(155, 193)); // Paving is at z=192, party z should be this value +1.
}

GAME_TEST(Issues, Issue1020) {
    // Test finishing the scavenger hunt quest. The game should not crash when there is no dialogue options.
    test.playTraceFromTestData("issue_1020.mm7", "issue_1020.json"); // Should not assert
}

GAME_TEST(Issues, Issue1033) {
    // Collisions: Getting stuck before wooden paving in Tatalia.
    // Vanilla bug where the party would be stopped by the vertical face of the paving edge instead of stepping onto
    // the floor poly above it. The save is positioned just in front of the broken stretch of the Tatalia (Out13.odm)
    // paving. Before the fix the party could not climb up; after the fix walking forward briefly lifts the party onto
    // the paving floor (z=192, party z=193) as it crosses the deck.
    auto zTape = tapes.custom([] { return pParty->pos.z; });
    auto posTape = tapes.custom([] { return pParty->pos; });
    test.loadGameFromTestData("issue_1033.mm7");
    test.startTaping();
    game.tick();
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(20);
    game.releaseKey(PlatformKey::KEY_UP);
    game.tick(5);
    // Party advanced from the starting point instead of being stuck against the paving edge.
    EXPECT_GT((posTape.back() - posTape.front()).length(), 100.0f);
    // And actually ended up on the paving.
    EXPECT_GE(zTape.back(), 193);
}

GAME_TEST(Issues, Issue1034) {
    // Crash when casting telekinesis outdoors.
    auto houseTape = tapes.house();
    auto statusTape = tapes.statusBar();
    test.playTraceFromTestData("issue_1034.mm7", "issue_1034.json");
    EXPECT_CONTAINS(statusTape, "Select Target"); // Telekinesis message.
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_WEAPON_SHOP_EMERALD_ISLAND)); // We have entered into the shop.
}

GAME_TEST(Issues, Issue1036) {
    // Elemental guilds taught Meditation instead of Learning.
    for (auto [house, position, yaw, award, skill] : {
             std::tuple(HOUSE_FIRE_GUILD_EMERALD_ISLAND, Vec3f(2386, 9696, 961), 180,
                        AWARD_MEMBERSHIP_FIRE_GUILD, SKILL_LEARNING),
             std::tuple(HOUSE_AIR_GUILD_EMERALD_ISLAND, Vec3f(7184, 9262, 385), 90,
                        AWARD_MEMBERSHIP_AIR_GUILD, SKILL_LEARNING),
             std::tuple(HOUSE_SPIRIT_GUILD_EMERALD_ISLAND, Vec3f(7822, 8664, 417), 0,
                        AWARD_MEMBERSHIP_SPIRIT_GUILD, SKILL_MEDITATION),
             std::tuple(HOUSE_BODY_GUILD_EMERALD_ISLAND, Vec3f(4600, 7762, 705), 270,
                        AWARD_MEMBERSHIP_BODY_GUILD, SKILL_MEDITATION)}) {
        test.prepareForNextTest();
        auto houseTape = tapes.house();
        auto skillTape = charTapes.haveSkills(skill);
        auto goldTape = tapes.gold();
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
        game.startNewGame();
        pParty->SetGold(1000);
        pParty->pCharacters[2].giveAward(award);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3); // Serena can learn both skills.
        game.tick();
        game.teleportTo(MAP_EMERALD_ISLAND, position, yaw); // In front of the guild's door.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option2"); // Comes after Buy Spells and the guild's magic skill.
        game.tick();
        EXPECT_EQ(houseTape, tape(HOUSE_INVALID, house));
        EXPECT_EQ(skillTape, tape({false, false, false, false}, {false, false, true, false}));
        EXPECT_EQ(goldTape, tape(1000, 0));
    }
}

GAME_TEST(Issues, Issue1038) {
    // Crash while fighting Eyes in Nighon Tunnels.
    // Was due to how iterating over a table of items blocking specific conditions was implemented, was tripping
    // either on CONDITION_SLEEP or CONDITION_INSANE - exact condition that used to trigger the bug is now lost to time.
    test.prepareForNextTest();
    game.startNewGame();
    auto conditionsTape = charTapes.conditions();
    test.startTaping();
    game.tick();
    pParty->pCharacters[0].SetCondition(CONDITION_SLEEP, 1);
    pParty->pCharacters[1].SetCondition(CONDITION_INSANE, 1);
    game.tick();
    pParty->pCharacters[0].SetCondition(CONDITION_INSANE, 1);
    pParty->pCharacters[1].SetCondition(CONDITION_SLEEP, 1);
    game.tick();
    pParty->pCharacters[0].receiveDamage(1, DAMAGE_FIRE);
    game.tick();
    pParty->pCharacters[0].SetCondition(CONDITION_INSANE, 1);
    pParty->pCharacters[1].SetCondition(CONDITION_SLEEP, 1);
    game.tick();
    pParty->pCharacters[0].SetCondition(CONDITION_SLEEP, 1);
    pParty->pCharacters[1].SetCondition(CONDITION_INSANE, 1);
    game.tick();
    pParty->pCharacters[1].SetCondition(CONDITION_UNCONSCIOUS, 1);
    game.tick();
    pParty->pCharacters[1].SetCondition(CONDITION_INSANE, 1);
    game.tick();
    pParty->pCharacters[1].SetCondition(CONDITION_SLEEP, 1);
    game.tick();

    EXPECT_EQ(conditionsTape.frontBack(), tape({ CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD },
                                                { CONDITION_SLEEP, CONDITION_UNCONSCIOUS, CONDITION_GOOD, CONDITION_GOOD }));
}

GAME_TEST(Issues, Issue1040) {
    // Entering the house of an NPC with no topics to offer, like the 4th dark advisor, crashed.
    auto screenTape = tapes.screen();
    auto houseTape = tapes.house();
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    NPCData &tolberti = pNPCStats->pNPCData[87]; // The 4th dark advisor. His topic stays hidden until the other three's quests are done.
    tolberti.house = HOUSE_PIT_HOSTEL_1; // He moves in once the party joins the Dark Guild.
    test.startTaping();
    game.teleportTo(MAP_PIT, Vec3f(-7558, -6672, 59), 180); // In front of his door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Enter the house. Tolberti lives there alone, so he talks right away.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Leave it.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAME));
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_PIT_HOSTEL_1, HOUSE_INVALID));
    EXPECT_CONTAINS(textTape.flatten(), [] (std::string_view text) { return text.starts_with("I, too, have a task for you in mind"); }); // He greets the party.
    EXPECT_MISSES(textTape.flatten(), "Robert the Wise"); // He doesn't offer his only topic.
}

GAME_TEST(Issues, Issue1051) {
    // Collision code asserts when fighting Magogs in Nighon Tunnels.
    // Note that the bug only reproduces on high fps, the trace is shot at 15ms per frame.
    auto frameTimeTape = tapes.config(engine->config->debug.TraceFrameTimeMs);
    test.playTraceFromTestData("issue_1051.mm7", "issue_1051.json");
    EXPECT_EQ(frameTimeTape, tape(15)); // Don't redo this at different FPS, the problem won't reproduce.
}

GAME_TEST(Issues, Issue1068a) {
    // Killing a monster asserted when a Scholar was hired and nobody had Learning.
    auto learningTape = charTapes.skillLevels(SKILL_LEARNING);
    auto expTape = charTapes.experiences();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    engine->config->debug.NoActors.setValue(false);
    pParty->pHirelings[0].name = "Scholar";
    pParty->pHirelings[0].profession = NPC_PROFESSION_SCHOLAR;
    Actor *magog = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_GOG_C, SPAWN_DUMMY);
    magog->hp = 1;
    for (int i = 0; i < 100 && magog->hp > 0; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Whoever has recovered strikes.
        game.tick();
    }
    EXPECT_EQ(learningTape, tape({0, 0, 0, 0})); // The Scholar adds to the experience, not to the skill.
    EXPECT_EQ(expTape.delta(), tape(132, 132, 132, 132)); // A quarter of the magog's 504 experience is 126, and the Scholar's 5% adds 6.
}

GAME_TEST(Issues, Issue1068b) {
    // Hiring an Arms Master asserted when somebody in the party didn't have the Armsmaster skill.
    auto armsmasterTape = charTapes.skillLevels(SKILL_ARMSMASTER);
    game.startNewGame();
    test.startTaping();
    game.tick();
    pParty->pHirelings[0].name = "Arms Master";
    pParty->pHirelings[0].profession = NPC_PROFESSION_ARMS_MASTER;
    game.tick();
    EXPECT_EQ(armsmasterTape, tape({1, 0, 0, 0}, {3, 2, 2, 2})); // Only Zoltan has the skill, the hireling adds 2 levels for everyone.
}

GAME_TEST(Issues, Issue1093) {
    // Town Portal on master can be cast near enemies
    auto screenTape = tapes.screen();
    auto manaTape = charTapes.mp(3);
    auto statusTape = tapes.statusBar();
    test.playTraceFromTestData("issue_1093.mm7", "issue_1093.json");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_GAME));
    EXPECT_EQ(manaTape, tape(355, 356)); // +1 mana from mana regen, no mana spent on spells.
    EXPECT_CONTAINS(statusTape, "Cast Town Portal");
    EXPECT_CONTAINS(statusTape, "Spell failed");
}

// 1100

GAME_TEST(Issues, Issue1115) {
    // Picking a Knight or Lord fight in the Arena with a level 21 party smashed the stack, because more monster types
    // fell into the level range than the fight setup had room for.
    for (auto [option, dialogue, monsters] : {std::tuple(2, DIALOGUE_ARENA_SELECT_KNIGHT, 20), std::tuple(3, DIALOGUE_ARENA_SELECT_LORD, 20)}) {
        SCOPED_TRACE(fmt::format("option={}", option));
        test.prepareForNextTest();
        auto dialogueTape = tapes.dialogueType();
        auto actorCountTape = tapes.custom([] { return static_cast<int>(pActors.size()); });
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        for (Character &character : pParty->pCharacters)
            character.uLevel = 21;
        game.teleportTo(MAP_ARENA, Vec3f(3840, 2810, 193), 270); // In front of the Arena Master's door.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("NpcDialogue_Option0"); // Arena.
        game.tick();
        game.pressGuiButton(fmt::format("NpcDialogue_Option{}", option));
        game.tick(2); // The Arena Master summons the monsters.

        EXPECT_CONTAINS(dialogueTape, dialogue);
        EXPECT_EQ(actorCountTape, tape(0, monsters));
        EXPECT_CONTAINS(soundsTape.flatten(), SOUND_51heroism03);
    }
}

GAME_TEST(Issues, Issue1155) {
    // Crash when pressing [Game Options] while talking to NPCs
    auto screenTape = tapes.screen();
    test.playTraceFromTestData("issue_1155.mm7", "issue_1155.json");
    EXPECT_MISSES(screenTape, SCREEN_SPELL_BOOK);
    EXPECT_MISSES(screenTape, SCREEN_REST);
    EXPECT_MISSES(screenTape, SCREEN_QUICK_REFERENCE);
    EXPECT_MISSES(screenTape, SCREEN_OPTIONS);
    EXPECT_MISSES(screenTape, SCREEN_BOOKS);
    EXPECT_CONTAINS(screenTape, SCREEN_CHARACTERS);
    EXPECT_CONTAINS(screenTape, SCREEN_BRANCHLESS_NPC_DIALOG);
}

GAME_TEST(Issues, Issue1164) {
    // PORTRAIT_NO animation ending abruptly - should show the character moving his/her head to the left,
    // then to the right.
    auto expressionTape = tapes.custom([] { return std::pair(pParty->pCharacters[0].portrait, gameTimer->time()); });
    auto frameTimeTape = tapes.config(engine->config->debug.TraceFrameTimeMs);
    test.playTraceFromTestData("issue_1164.mm7", "issue_1164.json");
    EXPECT_EQ(frameTimeTape, tape(15)); // Don't redo at other frame rates.

    auto isNo = [] (const auto &pair) { return pair.first == PORTRAIT_NO; };
    auto begin = std::find_if(expressionTape.begin(), expressionTape.end(), isNo);
    auto end = std::find_if_not(begin, expressionTape.end(), isNo);
    ASSERT_NE(end, expressionTape.end());

    // PORTRAIT_NO should take 144 ticks, minus one frame. This one frame is an implementation artifact,
    // shouldn't really be there, but for now we test it the way it actually works.
    auto ticks = end->second - begin->second;
    Duration frameTicks = Duration::fromRealtimeMilliseconds(15 + (1_ticks).realtimeMilliseconds() - 1 /* Round up! */);
    EXPECT_GE(ticks, 144_ticks - frameTicks);
}

GAME_TEST(Issues, Issue1175) {
    // Enemies not using ranged attacks in turn based mode indoors
    auto healthTape = tapes.totalHp();
    auto turnTape = tapes.turnBasedMode();
    test.playTraceFromTestData("issue_1175.mm7", "issue_1175.json");
    EXPECT_LT(healthTape.back(), healthTape.front());
    EXPECT_TRUE(turnTape.back());
}

GAME_TEST(Issues, Issue1191) {
    // Warlock's baby dragon added +3 to the elemental magic skills but missed spirit, mind and body.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();

    pParty->pCharacters[0].classType = CLASS_WARLOCK;
    pParty->pCharacters[2].classType = CLASS_WARLOCK;

    // A character without the skill takes the bonus too, so every skill gets a base to keep the expectation exact.
    for (Character &character : pParty->pCharacters)
        for (Skill skill : allMagicSkills())
            character.setSkillValue(skill, CombinedSkillValue::novice(4));

    // Nothing else grants a magic skill bonus here, so the dragon is the only thing that can move these later.
    for (const Character &character : pParty->pCharacters)
        for (Skill skill : allMagicSkills())
            EXPECT_EQ(character.getActualSkillValue(skill).level(), 4) << character.name << " " << static_cast<int>(skill);

    hireBabyDragon();

    for (const Character &character : pParty->pCharacters) {
        for (Skill skill : allMagicSkills()) {
            bool hasDragonBonus = character.classType == CLASS_WARLOCK && skill != SKILL_LIGHT && skill != SKILL_DARK;
            EXPECT_EQ(character.getActualSkillValue(skill).level(), hasDragonBonus ? 7 : 4)
                << character.name << " " << static_cast<int>(skill);
        }
    }
}

GAME_TEST(Issues, Issue1196) {
    // Assert fails in Character::playEmotion when character looks down
    auto expr = tapes.custom([] { return pParty->activeCharacter().portrait; });
    test.playTraceFromTestData("issue_1196.mm7", "issue_1196.json");
    EXPECT_MISSES(expr, PORTRAIT_32);
    EXPECT_CONTAINS(expr, PORTRAIT_LOOK_UP);
    EXPECT_CONTAINS(expr, PORTRAIT_LOOK_DOWN);
}

GAME_TEST(Issues, Issue1197) {
    // Assert on party death
    auto loc = tapes.map();
    auto deaths = tapes.deaths();
    test.playTraceFromTestData("issue_1197.mm7", "issue_1197.json");
    EXPECT_CONTAINS(loc, MAP_EMERALD_ISLAND); // make it back to emerald
    EXPECT_EQ(deaths.delta(), 1);
}

// 1200

GAME_TEST(Issues, Issue1226a) {
    // Check that food consumed while resting on different tiles is correct.
    engine->config->debug.NoActors.setValue(true);

    game.startNewGame();
    pParty->uNumFoodRations = 20;
    game.restAndHeal();
    EXPECT_EQ(pParty->uNumFoodRations, 18); // Standing on a bridge => rest should cost 2 food.

    game.teleportTo(MAP_LAND_OF_THE_GIANTS, Vec3f(10000, 4070, 1069), 0);
    game.restAndHeal();
    EXPECT_EQ(pOutdoor->pTerrain.tilesetByPos(pParty->pos), TILESET_SNOW);
    EXPECT_EQ(pParty->uNumFoodRations, 15); // Snow => rest should cost 3 food.

    game.teleportTo(MAP_LAND_OF_THE_GIANTS, Vec3f(11302, 4135, 0), 0);
    game.restAndHeal();
    EXPECT_EQ(pOutdoor->pTerrain.tilesetByPos(pParty->pos), TILESET_BADLANDS);
    EXPECT_EQ(pParty->uNumFoodRations, 11); // Badlands => rest should cost 4 food.

    game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-5100, 2100, 0), 0);
    game.restAndHeal();
    EXPECT_EQ(pParty->uNumFoodRations, 9); // Dungeon => rest should cost 2 food.

    game.teleportTo(MAP_HARMONDALE, Vec3f(-18000, 12500, 480), 0);
    game.restAndHeal();
    EXPECT_EQ(pOutdoor->pTerrain.tilesetByPos(pParty->pos), TILESET_DIRT);
    EXPECT_EQ(pParty->uNumFoodRations, 7); // Dirt => rest should cost 2 food.

    game.teleportTo(MAP_HARMONDALE, Vec3f(-16000, 12500, 0), 0);
    game.restAndHeal();
    EXPECT_EQ(pOutdoor->pTerrain.tilesetByPos(pParty->pos), TILESET_COBBLE_ROAD);
    EXPECT_EQ(pParty->uNumFoodRations, 5); // Road => rest should cost 2 food.
}

GAME_TEST(Issues, Issue1226b) {
    // Check that baby dragon consumes one additional food even when there are no warlocks in the party.
    auto foodTape = tapes.food();

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();

    hireBabyDragon();
    game.tick(1);
    game.restAndHeal();

    EXPECT_EQ(pOutdoor->getNumFoodRequiredToRestInCurrentPos(pParty->pos), 2);
    EXPECT_EQ(foodTape.delta(), -3); // +1 food consumed b/c of the baby dragon.
}

GAME_TEST(Issues, Issue1226c) {
    // Check that resting in repaired Castle Harmondale consumes 0 food.
    auto foodTape = tapes.food();

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();

    pParty->_questBits[QBIT_HARMONDALE_REBUILT] = true;
    game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-5100, 2100, 0), 0);
    game.restAndHeal();

    EXPECT_EQ(foodTape.delta(), 0);
}

GAME_TEST(Issues, Issue1251a) {
    // Wands cast their spell at novice skill 8 like in vanilla, whoever holds them. So a fireball wand rolls 8d6 per
    // charge, and takes 8 to 48 hp off a monster with no fire resistance.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();

    Item wand(ITEM_ALACORN_WAND_OF_FIREBALLS);
    wand.numCharges = wand.maxCharges = 20;
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, wand);

    auto hpTape = actorTapes.hp(0);
    auto chargesTape = tapes.custom([] { return pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND)->numCharges; });
    auto fireballsTape = tapes.custom([] {
        std::vector<std::pair<int, Mastery>> result;
        for (const SpriteObject &sprite : pSpriteObjects)
            if (sprite.uObjectDescID != 0 && sprite.uSpellID == SPELL_FIRE_FIREBALL)
                result.emplace_back(sprite.spell_level, sprite.spell_skill);
        return result;
    });
    game.spawnMonster(pParty->pos + Vec3f(0, 1500, 0), MONSTER_TITAN_C, SPAWN_DUMMY); // No fire resistance, so damage rolls aren't halved. Beefy enough to take all twenty.

    for (int i = 0; i < 1000 && pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND)->numCharges > 0; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
    }
    game.tick(20); // Let the last fireball land.
    test.stopTaping();

    EXPECT_EQ(chargesTape.frontBack(), tape(20, 0));
    EXPECT_EQ(fireballsTape.flatten().unique(), tape(std::pair(8, MASTERY_NOVICE)));
    auto damages = hpTape.reverse().adjacentDeltas().filter(_1 > 0);
    EXPECT_EQ(damages.size(), 20); // Every charge landed.
    EXPECT_GE(damages.min(), 8);
    EXPECT_LE(damages.max(), 48);
}

GAME_TEST(Issues, Issue1251b) {
    // A charm wand casts charm at novice mastery, which no character can do since charm is an expert spell. This used
    // to hit an assert because the charm duration was only known from expert up.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();

    Item wand(ITEM_ALACORN_WAND_OF_CHARMS);
    wand.numCharges = wand.maxCharges = 3;
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, wand);
    auto charmedTape = actorTapes.countByBuff(ACTOR_BUFF_CHARM);
    for (int i = 0; i < 3; i++)
        game.spawnMonster(pParty->pos + Vec3f(0, 600 + 300 * i, 0), MONSTER_TITAN_A, SPAWN_DUMMY); // No mind resistance, so charm always lands.

    for (int i = 0; i < 200 && pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND)->numCharges > 0; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
    }
    test.stopTaping();

    EXPECT_EQ(charmedTape, tape(0, 1, 2, 3)); // Each charge charms the closest monster that isn't charmed yet.
}

GAME_TEST(Issues, Issue1253) {
    // Right clicking on a hireling asserts if there is no active character
    auto popupBoxesTape = tapes.popupBoxes();
    auto textTape = tapes.allGUIWindowsText();
    test.playTraceFromTestData("issue_1253.mm7", "issue_1253.json");
    // A popup was shown, and the text was drawn.
    auto flatPopupBoxes = popupBoxesTape.flatten();
    auto flatText = textTape.flatten();
    EXPECT_GT(flatPopupBoxes.size(), 0);
    EXPECT_GT(flatText.filter([](const auto& s) { return s.starts_with("Perception skill is increased by"); }).size(), 0);
    EXPECT_FALSE(pParty->hasActiveCharacter());
    EXPECT_EQ(currentScreenType(), SCREEN_GAME);
}

GAME_TEST(Issues, Issue1255) {
    // The green wand in a magic shop couldn't be bought.
    auto houseTape = tapes.house();
    auto dialogueTape = tapes.dialogueType();
    auto wandTape = tapes.hasItem(ITEM_FAIRY_WAND_OF_LASHING);
    auto goldTape = tapes.gold();
    game.startNewGame();
    pParty->SetGold(10000);
    Item wand(ITEM_FAIRY_WAND_OF_LASHING); // Its picture is taller than the room above the top shelf.
    wand.SetIdentified();
    pParty->specialItemsInShops[HOUSE_MAGIC_SHOP_ERATHIA][1] = wand;
    pParty->PartyTimes.shopNextRefreshTime[HOUSE_MAGIC_SHOP_ERATHIA] = pParty->GetPlayingTime() + Duration::fromDays(1); // Opening Special would restock the shop otherwise.
    test.startTaping();
    game.teleportTo(MAP_ERATHIA, Vec3f(-6704, 6300, 661), 90); // In front of the door of Her Majesty's Magics.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Special.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 117, 93); // The wand, second on the top shelf.
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_MAGIC_SHOP_ERATHIA));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_SPECIAL));
    EXPECT_EQ(wandTape, tape(false, true));
    EXPECT_EQ(goldTape.delta(), -3000);
}

GAME_TEST(Issues, Issue1272) {
    // Game (but not UI) is frozen after death, until click.
    auto deathsTape = tapes.deaths();
    auto screenTape = tapes.screen();
    auto actorWiggleAfterDeath = tapes.custom([] {
        if (pParty->uNumDeaths == 0 || currentScreenType() != SCREEN_GAME)
            return 0;

        int result = 0;
        for (const Actor &actor : pActors)
            result += static_cast<int>(actor.pos.x);
        return result;
    });
    test.playTraceFromTestData("issue_1272.mm7", "issue_1272.json");
    EXPECT_EQ(deathsTape.delta(), +1); // Party did die.
    EXPECT_CONTAINS(screenTape, SCREEN_VIDEO); // Party death video should have played.
    EXPECT_GT(actorWiggleAfterDeath.size(), 2); // Time did flow after respawn, and actors did move around.
}

GAME_TEST(Issues, Issue1273) {
    // Assert when clicking on shop video area
    auto dialogueTape = tapes.dialogueType();
    test.playTraceFromTestData("issue_1273.mm7", "issue_1273.json");
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN));
}

GAME_TEST(Issues, Issue1274a) {
    // Right clicking in guild when not member brings up skill tooltips
    Pointi learning; // Where a member sees Learning, which Zoltan can learn.
    for (bool isMember : {true, false}) {
        test.prepareForNextTest();
        auto houseTape = tapes.house();
        auto textTape = tapes.allGUIWindowsText();
        engine->config->debug.NoMargaret.setValue(true);
        game.startNewGame();
        pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = isMember;
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        test.startTaping();
        if (isMember)
            learning = game.guiWidgetRect("HouseDialogue_Option2").center();
        game.moveMouse(learning);
        game.tick();
        game.pressButton(BUTTON_RIGHT);
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        EXPECT_EQ(houseTape, tape(HOUSE_FIRE_GUILD_EMERALD_ISLAND));
        EXPECT_EQ(textTape.flatten().contains([](const std::string &text) { return text.starts_with("Learning skill directly increases"); }), isMember);
    }
}

GAME_TEST(Issues, Issue1274b) {
    // The guild's topics go away after switching to a character who isn't a member. A right click where one had been
    // still brought up the skill's popup.
    auto houseTape = tapes.house();
    auto activeTape = tapes.activeCharacterIndex();
    auto textTape = tapes.allGUIWindowsText();
    engine->config->debug.NoMargaret.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = true;
    pParty->pCharacters[1]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = false;
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    test.startTaping();
    game.hoverGuiButton("HouseDialogue_Option2"); // Learning, which Zoltan and Roderick can both learn.
    game.tick();
    game.pressButton(BUTTON_RIGHT); // Zoltan is a member and sees the skill's popup.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();
    game.pressButton(BUTTON_RIGHT); // Roderick isn't, and the topics are gone.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    auto popupTape = textTape.map([](const auto &frame) {
        return frame.contains([](const std::string &text) { return text.starts_with("Learning skill directly increases"); });
    });
    EXPECT_EQ(houseTape, tape(HOUSE_FIRE_GUILD_EMERALD_ISLAND));
    EXPECT_EQ(activeTape, tape(0, 1));
    EXPECT_EQ(popupTape.unique(), tape(false, true, false));
}

GAME_TEST(Issues, Issue1275) {
    // Clicking a store button while holding item causes black screen
    auto heldTape = tapes.custom([] {return pParty->pPickedItem.itemId; });
    auto dialoTape = tapes.custom([] {if (window_SpeakInHouse != nullptr) return window_SpeakInHouse->currentDialogue(); return DIALOGUE_NULL; });
    test.playTraceFromTestData("issue_1275.mm7", "issue_1275.json");
    // make sure item is returned to inventory
    EXPECT_EQ(heldTape.frontBack(), tape(ITEM_NULL, ITEM_NULL));
    EXPECT_CONTAINS(heldTape, ITEM_LEATHER_ARMOR);
    // and we reach sell dialog
    EXPECT_CONTAINS(dialoTape, DIALOGUE_SHOP_SELL);
}

GAME_TEST(Issues, Issue1277) {
    // Crash when press enter on character skills tab
    test.playTraceFromTestData("issue_1277.mm7", "issue_1277.json");
    EXPECT_EQ(currentScreenType(), SCREEN_CHARACTERS);
}

GAME_TEST(Issues, Issue1281) {
    // Assert when drinking from THE WELL in Eofol.
    auto acTape = charTapes.ac(0);
    test.playTraceFromTestData("issue_1281.mm7", "issue_1281.json");
    EXPECT_EQ(acTape.delta(), -50); // We've hit the -50 AC branch in the script that used to trigger the assertion.
}

GAME_TEST(Issues, Issue1282) {
    // Picking up an item asserts.
    auto itemTape = tapes.hasItem(ITEM_LEATHER_ARMOR);
    auto totalObjectsTape = tapes.mapItemCount();
    test.playTraceFromTestData("issue_1282.mm7", "issue_1282.json");
    EXPECT_EQ(itemTape, tape(false, true));
    EXPECT_EQ(totalObjectsTape.delta(), -1);
}

GAME_TEST(Issues, Issue1283) {
    // The game crashed when the map book was closed in the same frame in which one of its buttons was clicked.
    for (const char *button : {"MapBook_ZoomIn", "MapBook_ZoomOut", "MapBook_Up", "MapBook_Down", "MapBook_Right", "MapBook_Left"}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        game.startNewGame();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_M); // Opens the map book.
        game.tick();
        game.pressGuiButton(button); // Click to zoom or scroll the map.
        game.pressAndReleaseKey(PlatformKey::KEY_M); // Closes the book.
        game.tick(5); // The bug drew the button here, after the closed book had deleted it.
        EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME));
    }
}

GAME_TEST(Issues, Issue1290a) {
    // Can't interact with the Accuracy well in Harmondale with the mouse.
    auto statusTape = tapes.statusBar();
    auto accuracyTape = charTapes.stat(0, ATTRIBUTE_ACCURACY);

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-8864, 17936, 384), 90, -45); // Look down into the well.

    Pid wellFace = Pid::face(pOutdoor->pBModels[97].faces[10]);
    const BLVFace &well = pOutdoor->face(wellFace);
    ASSERT_EQ(well.eventId, 228);
    ASSERT_EQ(pParty->activeCharacterIndex(), 0);
    ASSERT_FALSE(pParty->pCharacters[0]._characterEventBits[2]); // The well's once-per-character bit.
    EXPECT_TRUE(well.Clickable());

    Pointi waterPos(240, 130);
    game.moveMouse(waterPos);
    game.tick();
    Vis_PIDAndDepth picked = engine->PickMouseForTargeting();
    ASSERT_EQ(picked.pid, wellFace);
    ASSERT_LT(picked.depth, engine->config->gameplay.MouseInteractionDepth.value());

    game.pressAndReleaseButton(BUTTON_LEFT, waterPos);
    game.tick(3);
    EXPECT_EQ(accuracyTape.delta(), 2);
    EXPECT_CONTAINS(statusTape, "+2 Accuracy (Permanent)");
}

GAME_TEST(Issues, Issue1290b) {
    // Can't enter Alloyed Weapons in Tatalia with the mouse, clicking its door says "Nothing here".
    auto houseTape = tapes.house();

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_TATALIA, Vec3f(-18100, 4810, 0), 0);
    test.startTaping();
    game.pointMouseAtFace(pOutdoor->pBModels[72].faces[41]); // The door of Alloyed Weapons.
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_WEAPON_SHOP_TATALIA_2));
}

GAME_TEST(Issues, Issue1290c) {
    // A double door in Fort Riverstride can't be opened from behind, clicking its back says "Nothing here".
    auto doorTape = tapes.doorStates({3, 4});

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_FORT_RIVERSTRIDE, Vec3f(-440, 1660, -453), 270);
    test.startTaping();
    game.pointMouseAtFace(618); // The back of one leaf. The map data marks only its front and edge clickable.
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(23); // The doors open.
    EXPECT_EQ(doorTape, tape({DOOR_CLOSED, DOOR_CLOSED}, {DOOR_OPENING, DOOR_OPENING}, {DOOR_OPEN, DOOR_OPEN}));
}

GAME_TEST(Issues, Issue1290d) {
    // A floor face in The Lincoln shares its event with the pressure plates next to it, but isn't a plate itself.
    // Clicking it should say "Nothing here", only stepping on the plates fires the event, which closes these doors.
    auto statusTape = tapes.statusBar();

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_LINCOLN, Vec3f(2100, -960, 219), 180);
    engine->_persistentVariables.mapVars[2] = 1; // The plates only close the doors with the power restored.
    auto doorTape = tapes.doorStates({35, 36});
    test.startTaping();
    game.pointMouseAtFace(668);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(26); // The doors open.

    game.teleportTo(MAP_LINCOLN, Vec3f(2500, -4909, 1484), 180, -45);
    game.pointMouseAtFace(571);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    EXPECT_CONTAINS(statusTape, "Nothing here");
    EXPECT_EQ(doorTape, tape({DOOR_CLOSED, DOOR_CLOSED}, {DOOR_OPENING, DOOR_OPENING}, {DOOR_OPEN, DOOR_OPEN}));

    game.teleportTo(MAP_LINCOLN, Vec3f(2352, -4928, 1484), 180); // On a plate.
    game.tick(25); // The doors close.
    EXPECT_EQ(doorTape, tape({DOOR_CLOSED, DOOR_CLOSED}, {DOOR_OPENING, DOOR_OPENING}, {DOOR_OPEN, DOOR_OPEN}, {DOOR_CLOSING, DOOR_CLOSING}, {DOOR_CLOSED, DOOR_CLOSED}));
}

GAME_TEST(Issues, Issue1293) {
    // Hovering the black bars of a letterboxed window with the spellbook open asserted. The highlight code indexed the
    // Z-buffer with a mouse position outside the render area.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    for (int y : {-30, 510}) { // Top bar, bottom bar.
        SCOPED_TRACE(fmt::format("y={}", y));
        test.prepareForNextTest();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        game.resizeWindow(640, 600); // 60 px black bars above and below the 640x480 render area.
        pParty->setActiveCharacterIndex(3); // The sorcerer, so the spellbook has pages to draw.
        game.pressAndReleaseKey(PlatformKey::KEY_C);
        game.tick(2);
        ASSERT_EQ(currentScreenType(), SCREEN_SPELL_BOOK);

        auto texturesTape = tapes.hudTextures();
        test.startTaping();
        game.moveMouse(320, y);
        game.tick(2);
        test.stopTaping();
        ASSERT_EQ(mouse->position().y, y); // Not clamped to the render area.
        EXPECT_EQ(currentScreenType(), SCREEN_SPELL_BOOK);
        EXPECT_CONTAINS(texturesTape.back(), "sbfs03"); // Torch Light's icon, drawn by the highlight code that crashed.
    }
}

GAME_TEST(Issues, Issue1294) {
    // The recovery time of a fast shooter with a blaster or a bow went below zero, so shots took no recovery.
    for (auto [slot, weapon, projectile] : {std::tuple(ITEM_SLOT_MAIN_HAND, ITEM_BLASTER, SPRITE_PROJECTILE_BLASTER),
                                            std::tuple(ITEM_SLOT_BOW, ITEM_GRIFFIN_BOW, SPRITE_PROJECTILE_ARROW)}) {
        SCOPED_TRACE(fmt::format("weapon={}", std::to_underlying(weapon)));
        test.prepareForNextTest();
        auto spritesTape = tapes.sprites();
        auto activeAndRecoveringTape = tapes.custom([] { return std::pair(pParty->activeCharacterIndex(), pParty->pCharacters[0].timeToRecovery > 0_ticks); });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pPartyBuffs[PARTY_BUFF_HASTE].Apply(pParty->GetPlayingTime() + Duration::fromDays(1), MASTERY_GRANDMASTER, 30, 0, 0);
        Character &shooter = pParty->pCharacters[0];
        shooter._stats[ATTRIBUTE_SPEED] = 500;
        shooter.setSkillValue(SKILL_BOW, CombinedSkillValue(60, MASTERY_GRANDMASTER)); // Makes bows faster, but not blasters.
        shooter.inventory.clear();
        shooter.inventory.equip(slot, Item(weapon));
        test.startTaping();
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Shoot.
        game.tick();
        EXPECT_EQ(shooter.GetAttackRecoveryTime(slot == ITEM_SLOT_BOW), 5_ticks); // The shortest recovery time that the config allows for blasters and bows.
        EXPECT_CONTAINS(spritesTape.flatten(), projectile);
        EXPECT_EQ(activeAndRecoveringTape, tape(std::pair(0, false), std::pair(1, true))); // The shooter has to recover, so the next character takes over.
    }
}

// 1300

GAME_TEST(Issues, Issue1301a) {
    // A character incapacitated by a script stayed selected during the movement phase of turn-based mode.
    for (auto [turnBased, skipIncapacitated] : {std::pair(false, true), std::pair(true, true), std::pair(true, false)}) {
        SCOPED_TRACE(fmt::format("turnBased={} skipIncapacitated={}", turnBased, skipIncapacitated));
        test.prepareForNextTest();
        engine->config->gameplay.TurnBasedFocusSkipsIncapacitated.setValue(skipIncapacitated);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        engine->config->debug.NoActors.setValue(false);
        if (turnBased) {
            game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
            for (int i = 0; i < 200 && pTurnEngine->turn_stage != TE_MOVEMENT; ++i) {
                if (pTurnEngine->turn_stage == TE_ATTACK && pParty->hasActiveCharacter() && !pParty->activeCharacter().timeToRecovery)
                    game.pressAndReleaseKey(PlatformKey::KEY_B); // Pass.
                game.tick();
            }
            ASSERT_EQ(pTurnEngine->turn_stage, TE_MOVEMENT);
        }
        ASSERT_EQ(pParty->bTurnBasedModeOn, turnBased);
        ASSERT_TRUE(pParty->hasActiveCharacter());
        ASSERT_TRUE(pParty->activeCharacter().CanAct());
        int activeCharacterIndex = pParty->activeCharacterIndex();
        Character &character = pParty->activeCharacter();

        auto activeTape = tapes.activeCharacterIndex();
        test.startTaping();
        game.tick();
        character.SetCondition(CONDITION_ERADICATED, 1);
        game.tick(2);
        test.stopTaping();

        ASSERT_TRUE(character.conditions.has(CONDITION_ERADICATED));
        if (turnBased)
            ASSERT_EQ(pTurnEngine->turn_stage, TE_MOVEMENT);
        if (!skipIncapacitated)
            EXPECT_EQ(activeTape, tape(activeCharacterIndex));
        if (skipIncapacitated && turnBased)
            EXPECT_EQ(activeTape, tape(activeCharacterIndex, -1)); // Outside the attack stage turn-based mode has no queue head to fall back on, so no one ends up selected.
        if (skipIncapacitated && !turnBased) {
            EXPECT_EQ(activeTape, tape(activeCharacterIndex, activeCharacterIndex + 1)); // Realtime mode stops on the first character that can act.
            EXPECT_TRUE(pParty->activeCharacter().CanAct());
        }
    }
}

GAME_TEST(Issues, Issue1301b) {
    // Eradicating the party on the first frame of the turn-based attack stage used to crash on an empty turn queue.
    test.prepareForNextTest();
    engine->config->debug.NoActors.setValue(true); // A monster would keep the turn queue from ever emptying.
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);

    auto deathsTape = tapes.deaths();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    for (int i = 0; i < 200 && pTurnEngine->turn_stage != TE_ATTACK; ++i)
        game.tick();
    ASSERT_EQ(pTurnEngine->turn_stage, TE_ATTACK);
    for (Character &character : pParty->pCharacters)
        character.SetCondition(CONDITION_ERADICATED, 1);
    game.tick(10);
    test.stopTaping();

    EXPECT_EQ(deathsTape.delta(), +1);
    EXPECT_FALSE(pParty->bTurnBasedModeOn);
    EXPECT_EQ(pParty->canActCount(), 4);
}

GAME_TEST(Issues, Issue1315) {
    // The game asserted when the last character died in turn-based mode.
    auto deathsTape = tapes.deaths();
    auto mapTape = tapes.map();
    auto stateTape = tapes.custom([] { return std::tuple(pParty->bTurnBasedModeOn, uGameState); });
    game.startNewGame();
    pParty->SetGold(5000); // The well grants wishes only to a party with this much gold.
    pParty->_questBits.set(QBIT_ESCAPED_EMERALD_ISLE); // The party comes back to life in Harmondale.
    pParty->_questBits.set(QBIT_ARCHIBALD_MET_IN_LAND_OF_THE_GIANTS); // Otherwise he starts to talk when the party arrives.
    game.teleportTo(MAP_LAND_OF_THE_GIANTS, Vec3f(14851, 3839, 993), 45); // In front of a well.
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enter turn-based mode.
    game.tick(6); // The party's turn comes.
    for (int i = 0; i < 100 && pParty->uNumDeaths == 0; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Drink from the well. One drink in four kills or petrifies the character.
        game.tick();
    }
    game.skipLoadingScreen();
    game.tick(10); // The game goes on in Harmondale.
    EXPECT_EQ(deathsTape.delta(), +1);
    EXPECT_EQ(mapTape, tape(MAP_LAND_OF_THE_GIANTS, MAP_HARMONDALE)); // Land of the Giants -> Harmondale.
    EXPECT_EQ(stateTape, tape(std::tuple(false, GAME_STATE_PLAYING),
                              std::tuple(true, GAME_STATE_PLAYING),
                              std::tuple(false, GAME_STATE_PARTY_DIED), // Instant switch from turn-based & alive into realtime & dead,
                              std::tuple(false, GAME_STATE_PLAYING)));  // meaning that the party died in turn-based mode.
}

GAME_TEST(Prs, Pr1325) {
    // Trolls drop vials of troll blood.
    auto vialsTape = tapes.mapItemCount(ITEM_REAGENT_VIAL_OF_TROLL_BLOOD);
    auto deadTape = actorTapes.countByState(Dead);
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    engine->config->debug.NoActors.setValue(false);
    for (int i = 0; i < 50; i++)
        game.spawnMonster(pParty->pos + Vec3f(0, 1000, 0), MONSTER_TROLL_A, SPAWN_DUMMY)->hp = 1;
    game.castQuickSpell(3, SPELL_FIRE_FIREBALL); // The trolls all stand in one spot, so one fireball gets them all.
    game.tick(20); // The fireball lands, and the trolls fall.
    EXPECT_GT(vialsTape.delta(), 0); // We got some vials. Each troll has a 20% chance to drop one.
    EXPECT_EQ(deadTape.delta(), +50); // And a lot of dead trolls.
}

GAME_TEST(Issues, Issue1331) {
    // "of David" enchanted bows should do double damage against Titans.
    test.prepareForNextTest(100, RANDOM_ENGINE_SEQUENTIAL);

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();

    // Equip Bow-of-David on char0. Expert bow shoots one arrow per shot. Haste + max speed cut recovery.
    Character &char0 = pParty->pCharacters[0];
    Item bow(ITEM_CROSSBOW);
    bow.specialEnchantment = ITEM_ENCHANTMENT_TITAN_SLAYING;
    char0.inventory.equip(ITEM_SLOT_BOW, bow);
    char0.setSkillValue(SKILL_BOW, CombinedSkillValue(15, MASTERY_EXPERT));
    char0._stats[ATTRIBUTE_SPEED] = 500;
    pParty->pPartyBuffs[PARTY_BUFF_HASTE].Apply(pParty->GetPlayingTime() + Duration::fromDays(1), MASTERY_GRANDMASTER, 30, 0, 0);
    EXPECT_EQ(char0.GetRangedDamageString(), "4 - 8");

    // Spawn a stationary titan with no resistances so that damage rolls aren't halved.
    auto hpTape = actorTapes.hp(0);
    game.spawnMonster(pParty->pos + Vec3f(0, 1500, 0), MONSTER_TITAN_A, SPAWN_STATIONARY | SPAWN_NO_RESISTANCES);

    for (int i = 0; i < 500; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
    }
    test.stopTaping();

    // Per-shot damage is fully deterministic with sequential RNG + resPhysical=0: crossbow rolls 4d2 (always 6
    // with sequential rng), doubled by titan-slaying = 12. Expert bow shoots one arrow per shot, so every damage
    // delta is the same. Without titan-slaying it would be 6.
    auto damages = hpTape.reverse().adjacentDeltas().filter(_1 > 0);
    EXPECT_EQ(damages.minMax(), tape(12, 12));
}

GAME_TEST(Issues, Issue1338) {
    // Casting telepathy on an actor and then killing it results in the actor not dropping any gold.
    auto deadTape = actorTapes.idsByState(AIState::Dead);
    auto statusTape = tapes.statusBar();
    auto goldTape = tapes.gold();
    auto peasantGoldTape = tapes.custom([] { return pActors[18].items[3].goldAmount; });
    test.playTraceFromTestData("issue_1338.mm7", "issue_1338.json");
    EXPECT_EQ(deadTape, tape({}, {18}, {})); // Alive -> Dead -> corpse picked up.
    EXPECT_GT(peasantGoldTape.max(), 0); // Peasant should have had gold generated.
    EXPECT_EQ(goldTape.delta(), peasantGoldTape.max());
    EXPECT_CONTAINS(statusTape, fmt::format("{} gold", peasantGoldTape.max())); // Telepathy status message.
    EXPECT_CONTAINS(statusTape, fmt::format("You found {} gold!", peasantGoldTape.max())); // Corpse pickup message.
}

GAME_TEST(Issues, Issue1340) {
    // Gold piles in chests were generated with 0 gold.
    auto goldTape = tapes.gold();
    auto mapTape = tapes.map();
    auto statusTape = tapes.statusBar();
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pCharacters[0].setSkillValue(SKILL_TRAP_DISARM, CombinedSkillValue(10, MASTERY_GRANDMASTER)); // The chests are trapped.
    test.startTaping();
    for (Vec3f pos : {Vec3f(-5824, 4250, 896), Vec3f(-5456, 4250, 896), Vec3f(-5040, 4250, 896)}) { // In front of three chests upstairs, a single one may come without gold.
        pParty->pCharacters[0].inventory.clear(); // Makes room for what's in the chest.
        game.teleportTo(MAP_CASTLE_HARMONDALE, pos, 90);
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Open the chest.
        game.tick();
        for (int i = 0; i < 20; i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Take one item, or one pile of gold.
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Close the chest.
        game.tick();
    }

    // Emerald Isle -> Castle Harmondale. Map change is important because we want to trigger map respawn on first visit.
    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_CASTLE_HARMONDALE));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST, SCREEN_GAME, SCREEN_CHEST, SCREEN_GAME, SCREEN_CHEST, SCREEN_GAME));
    EXPECT_GT(goldTape.delta(), 0); // Party should have picked some gold from the chests.
    EXPECT_MISSES(statusTape, "You found 0 gold!"); // No piles of 0 size.
    for (int gold : goldTape.adjacentDeltas())
        EXPECT_CONTAINS(statusTape, fmt::format("You found {} gold!", gold));
}

GAME_TEST(Issues, Issue1341) {
    // Stealing gold from a peasant always came up empty.
    auto goldTape = tapes.gold();
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();

    pParty->pCharacters[1].setSkillValue(SKILL_STEALING, CombinedSkillValue(10, MASTERY_GRANDMASTER));
    Actor *peasant = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A,
                                       SPAWN_FRIENDLY | SPAWN_STATIONARY);

    // Only some steals go for the gold, so keep trying.
    for (int i = 0; i < 20 && goldTape.delta() == 0; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Roderick.
        game.pointMouseAtActor(peasant->id);
        game.pressAndReleaseButton(BUTTON_LEFT, MOD_CTRL);
        game.tick();
        while (pParty->pCharacters[1].timeToRecovery)
            game.tick();
    }

    EXPECT_GT(goldTape.delta(), 0);
    EXPECT_CONTAINS(statusTape, fmt::format("Roderick stole {} gold!", goldTape.delta()));
}

GAME_TEST(Issues, Issue1342) {
    // Gold piles are generated with 0 gold.
    game.startNewGame();
    game.teleportTo(MAP_DRAGONS_LAIR, Vec3f(-3375, 2124, -49), 270); // First visit, so the map spawns its random treasure.

    int piles = 0;
    for (const SpriteObject &sprite : pSpriteObjects) {
        if (sprite.uObjectDescID != 0 && sprite.containing_item.isGold()) {
            EXPECT_GT(sprite.containing_item.goldAmount, 0);
            piles++;
        }
    }
    EXPECT_GT(piles, 0);
}

GAME_TEST(Issues, Issue1362) {
    // HP/SP hint doesn't show when hovering over the SP bar
    game.startNewGame();
    game.tick(1);
    engine->_statusBar->clearEvent();

    game.moveMouse(104, 426);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "45 / 45 Hit Points    0 / 0 Spell Points");
    game.moveMouse(219, 426);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "39 / 39 Hit Points    0 / 0 Spell Points");
    game.moveMouse(333, 426);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "35 / 35 Hit Points    22 / 22 Spell Points");
    game.moveMouse(449, 426);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "22 / 22 Hit Points    36 / 36 Spell Points");
}

GAME_TEST(Issues, Issue1364) {
    // Saving in the Arena opened the save screen and reported the game saved, but no save was written. The game menu's
    // save button should say "No saving in the Arena" there instead, and still open the save screen elsewhere.
    for (auto [map, pos] : {std::pair(MAP_HARMONDALE, Vec3f(-5692, 11137, 1)), std::pair(MAP_ARENA, Vec3f(3844, 2906, 193))}) {
        SCOPED_TRACE(fmt::format("map={}", std::to_underlying(map)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto statusTape = tapes.statusBar();
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        game.teleportTo(map, pos, 0);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_SaveGame");
        game.tick(2);

        if (map == MAP_ARENA) {
            EXPECT_EQ(screenTape, tape(SCREEN_MENU));
            EXPECT_CONTAINS(statusTape, "No saving in the Arena");
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_SAVEGAME));
            EXPECT_MISSES(statusTape, "No saving in the Arena");
            EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
        }
    }
}

GAME_TEST(Issues, Issue1368) {
    // maybeWakeSoloSurvivor() error.
    auto canActTape = tapes.custom([] { return pParty->canActCount(); });
    auto sleepTape = tapes.custom([] { return pParty->pCharacters[0].conditions.has(CONDITION_SLEEP); });

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();

    // Floating eyes cast sleep, spawn some & see what happens.
    engine->config->debug.NoActors.setValue(false);
    for (int i = 0; i < 10; i++)
        game.spawnMonster(pParty->pos + Vec3f(0, 200, 0) + Vec3f(grng->randomInSegment(-50, 50), grng->randomInSegment(-50, 50), 0), MONSTER_BEHOLDER_A);
    game.tick(100);

    EXPECT_EQ(canActTape.min(), 0); // No one can act - try waking.
    EXPECT_CONTAINS(sleepTape, true); // Should've been asleep.
}

GAME_TEST(Issues, Issue1370) {
    // The portrait of a character who spoke didn't talk.
    auto talkingTape = charTapes.custom(0, [](const Character &character) { return character.portrait == PORTRAIT_TALK; });
    auto soundsTape = tapes.sounds();
    auto yellowAlertTape = tapes.custom([] { return pParty->GetYellowAlert(); });
    game.startNewGame();
    game.teleportTo(MAP_DRAGONS_LAIR, Vec3f(752, 2229, 1), 0); // In front of the exit.
    test.startTaping();
    game.tick(); // The party notices the monsters.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Asks whether to leave, and the first character wants to get out of here.
    game.tick();
    EXPECT_EQ(yellowAlertTape, tape(true)); // Nobody would speak at the exit without monsters nearby.
    EXPECT_EQ(talkingTape, tape(false, true)); // With the bug the portrait didn't talk at all.
    auto mouthTape = charTapes.custom(0, [](const Character &character) { return character.portraitImageIndex; }); // Starts during the talk, because a wink before it would look like moving lips.
    game.tick(7);
    EXPECT_EQ(talkingTape, tape(false, true)); // Still talking after 0.8 seconds, the line takes 0.9.
    EXPECT_GT(mouthTape.size(), 1); // The lips moved.
    game.tick(3); // The character finishes speaking. Don't wait longer, a random character comments on the lair soon after.
    SoundId line = pParty->pCharacters[0].speechSounds(SPEECH_LEAVE_DUNGEON).front(); // This voice has only one line for leaving.
    EXPECT_EQ(soundsTape.flatten().count(line), 1);
    EXPECT_EQ(talkingTape, tape(false, true, false));
}

GAME_TEST(Issues, Issue1371) {
    // Party got stuck on the last step of the stairs to the ship's quarter deck, depending on the angle of approach.
    for (auto [x, yaw] : {std::pair(11300, 90), std::pair(11340, 90), std::pair(11260, 60)}) {
        test.prepareForNextTest();
        auto zTape = tapes.custom([] { return pParty->pos.z; });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(x, -162, 202), yaw); // At the foot of the stairs.
        test.startTaping();
        game.pressKey(PlatformKey::KEY_UP);
        game.tick(25); // The party walks up the stairs.
        game.releaseKey(PlatformKey::KEY_UP);
        EXPECT_GT(zTape.max(), 448);
    }
}

GAME_TEST(Issues, Issue1383) {
    // Negative buying prices for characters with GM Merchant.
    uCurrentlyLoadedLevelType = LEVEL_INDOOR;
    pIndoor->dlv.reputation = 0; // Reputation is used for price calculations.

    Character character;
    character.pActiveSkills[SKILL_MERCHANT] = CombinedSkillValue(10, MASTERY_GRANDMASTER);
    Item item;
    item.itemId = ITEM_SPELLBOOK_ARMAGEDDON;
    int gmPrice = PriceCalculator::itemBuyingPriceForPlayer(&character, item.GetValue(), 10.0f);
    EXPECT_EQ(gmPrice, 7500);
    EXPECT_EQ(item.GetValue(), 7500);

    // Also check prices w/o skill, just in case.
    character.pActiveSkills[SKILL_MERCHANT] = CombinedSkillValue();
    int noobPrice = PriceCalculator::itemBuyingPriceForPlayer(&character, item.GetValue(), 10.0f);
    EXPECT_EQ(noobPrice, 75000);

    // Restore level type.
    uCurrentlyLoadedLevelType = LEVEL_NULL;
}

GAME_TEST(Issues, Issue1389) {
    // A right click on the Shoot Bonus of a character with a blaster and no bow asserted. It should show the recovery
    // time of the blaster.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BLASTER));
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // The character is active, so this opens the stats screen.
    game.tick();
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("CharacterScreen_StatArea17").center()); // The Shoot Bonus. The tooltip shows while the button is held.
    game.tick();
    EXPECT_CONTAINS(textTape.back(), "Shoot Bonus is the sum of all factors (skill, spells, Accuracy, etc.) that influence your "
                                     "character's chance to hit monsters with an equipped bow.\n\nRecovery time: 30");
    EXPECT_EQ(pParty->pCharacters[0].GetAttackRecoveryTime(false), 30_ticks); // A blaster shot really takes that long to recover from.
    game.releaseButton(BUTTON_RIGHT);
}

// 1400

GAME_TEST(Issues, Issue1429a) {
    // Lich regen is broken. Check that having a lich jar regens SP.
    auto mpTape = charTapes.mp(3);
    auto hpTape = charTapes.hp(3);
    auto timeTape = tapes.time();
    test.playTraceFromTestData("issue_1429a.mm7", "issue_1429a.json", [] {
        EXPECT_TRUE(characterHasJar(3, 3)); // Has own jar.
    });
    EXPECT_GE(timeTape.delta(), Duration::fromHours(3));
    EXPECT_EQ(mpTape.delta(), +36); // Wait three hours => +36 sp.
    EXPECT_EQ(hpTape.delta(), 0);
}

GAME_TEST(Issues, Issue1429b) {
    // Lich regen is broken. Check that having another char's lich jar doesn't help with regen.
    auto mpTape = charTapes.mp(3);
    auto hpTape = charTapes.hp(3);
    auto timeTape = tapes.time();
    test.playTraceFromTestData("issue_1429b.mm7", "issue_1429b.json", [] {
        EXPECT_TRUE(!characterHasJar(3, 3)); // Doesn't have own jar.
        EXPECT_TRUE(characterHasJar(3, 2)); // Has #2's jar.
        EXPECT_TRUE(characterHasJar(2, 3)); // #2 has #3's jar.
    });
    EXPECT_GE(timeTape.delta(), Duration::fromHours(1));
    EXPECT_EQ(mpTape.delta(), -24); // Wait an hour => -24 sp.
    EXPECT_EQ(hpTape.delta(), -24); // Wait an hour => -24 hp.
}

GAME_TEST(Issues, Issue1429c) {
    // Lich regen is broken. HP/MP is drained down to half of max HP/MP if the char doesn't have his/her own jar.
    auto mpTape = charTapes.mp(3);
    auto hpTape = charTapes.hp(3);
    auto timeTape = tapes.time();
    auto jarsTape = tapes.hasItem(ITEM_QUEST_LICH_JAR_FULL);
    test.playTraceFromTestData("issue_1429c.mm7", "issue_1429c.json");
    EXPECT_EQ(jarsTape, tape(false)); // No jars.
    EXPECT_GE(timeTape.delta(), Duration::fromHours(23));
    EXPECT_EQ(mpTape.front(), pParty->pCharacters[3].GetMaxMana());
    EXPECT_EQ(mpTape.back(), pParty->pCharacters[3].GetMaxMana() / 2);
    EXPECT_EQ(hpTape.front(), pParty->pCharacters[3].GetMaxHealth());
    EXPECT_EQ(hpTape.back(), pParty->pCharacters[3].GetMaxHealth() / 2);
}

GAME_TEST(Issues, Issue1430) {
    // Party can't die of exhaustion.
    // This happened to be a non-issue. Party CAN die of exhaustion, but on 100 realtime seconds per frame party was
    // slamming into the ground upon respawn at 100g & insta-dying. We just check here that this doesn't happen.
    test.prepareForNextTest(100000, RANDOM_ENGINE_MERSENNE_TWISTER); // 100 realtime seconds per frame.
    engine->config->debug.NoActors.setValue(true);

    auto deathsTape = tapes.deaths();
    auto hpsTape = charTapes.hps();
    auto statusTape = tapes.statusBar();

    game.startNewGame();
    test.startTaping();
    game.tick(300); // 30k realtime seconds, enough for exhaustion death and revival.

    EXPECT_EQ(deathsTape.delta(), 1);
    EXPECT_EQ(hpsTape.back(), tape(1, 1, 1, 1));

    // We check the string below with starts_with b/c it contains Windows-1252-encoded "..." as last char. Doh.
    EXPECT_CONTAINS(statusTape, [](std::string_view status) { return status.starts_with("Once again you've cheated death!"); });
}

GAME_TEST(Prs, Pr1440) {
    // Frame table search is off by 1 tick.
    std::vector<TextureFrameData> frames;

    TextureFrameData &frame0 = frames.emplace_back();
    frame0.textureName = "dec33b";
    frame0.animationLength = 16_ticks;
    frame0.frameLength = 8_ticks;
    frame0.flags = FRAME_HAS_MORE | FRAME_FIRST;
    std::shared_ptr<GraphicsImage> tex0 = assets->getBitmap(frame0.textureName);

    TextureFrameData &frame1 = frames.emplace_back();
    frame1.textureName = "dec33d";
    frame1.animationLength = 0_ticks;
    frame1.frameLength = 8_ticks;
    frame1.flags = 0;
    std::shared_ptr<GraphicsImage> tex1 = assets->getBitmap(frame1.textureName);

    TextureFrameTable table(std::move(frames));

    for (int i = 0; i < 8; i++)
        EXPECT_EQ(table.animationFrame(0, Duration::fromTicks(i)), tex0) << i;
    for (int i = 8; i < 16; i++)
        EXPECT_EQ(table.animationFrame(0, Duration::fromTicks(i)), tex1) << i;
    for (int i = 16; i < 24; i++)
        EXPECT_EQ(table.animationFrame(0, Duration::fromTicks(i)), tex0) << i;
    for (int i = 24; i < 32; i++)
        EXPECT_EQ(table.animationFrame(0, Duration::fromTicks(i)), tex1) << i;
}

GAME_TEST(Issues, Issue1447) {
    // Fire Bolt, Fireball and Acid Burst flew without a trail of particles in turn-based mode.
    for (auto [spell, sprite, impactSprite] : {
            std::tuple(SPELL_FIRE_FIRE_BOLT, SPRITE_SPELL_FIRE_FIRE_BOLT, SPRITE_SPELL_FIRE_FIRE_BOLT_IMPACT),
            std::tuple(SPELL_FIRE_FIREBALL, SPRITE_SPELL_FIRE_FIREBALL, SPRITE_SPELL_FIRE_FIREBALL_IMPACT),
            std::tuple(SPELL_WATER_ACID_BURST, SPRITE_SPELL_WATER_ACID_BURST, SPRITE_SPELL_WATER_ACID_BURST_IMPACT)}) {
        SCOPED_TRACE(fmt::format("spell={}", std::to_underlying(spell)));
        test.prepareForNextTest();
        auto particlesTape = tapes.custom([] {
            return std::ranges::count_if(engine->particle_engine->pParticles, [] (const Particle &particle) { return particle.type != ParticleType_Invalid; });
        });
        auto turnBasedTape = tapes.turnBasedMode();
        auto spritesTape = tapes.sprites();
        engine->config->debug.AllMagic.setValue(true);
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enter turn-based mode.
        game.tick(6); // Turn-based mode opens with the monsters' turn, which takes half a second.
        test.startTaping();
        game.castQuickSpell(0, spell);
        game.tick(3); // The projectile is in flight.
        EXPECT_EQ(turnBasedTape, tape(true));
        EXPECT_CONTAINS(spritesTape.flatten(), sprite);
        EXPECT_MISSES(spritesTape.flatten(), impactSprite); // The impact emits particles even with the bug.
        EXPECT_GT(particlesTape.max(), 0);
    }
}

GAME_TEST(Issues, Issue1449) {
    // Turn-based overlays are broken. Opening hand isn't animated, hourglass isn't animated.
    test.prepareForNextTest(20, RANDOM_ENGINE_MERSENNE_TWISTER); // 50fps, so that we see the animations.
    auto iconsTape = tapes.hudTextures();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enter turn-based mode.
    game.tick(1000 / 20); // Wait 1s.
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Attack with each char.
        game.tick();
    }
    game.pressKey(PlatformKey::KEY_DOWN); // Walk.
    game.tick(500 / 20);
    game.releaseKey(PlatformKey::KEY_DOWN);
    game.tick(500 / 20); // Wait 0.5s.
    test.stopTaping();

    // This is a test for the taping framework itself. The first & last elements in a tape recorded from a call observer
    // shouldn't be empty.
    EXPECT_FALSE(iconsTape.front().empty());
    EXPECT_FALSE(iconsTape.back().empty());

    // Then we just check that the necessary animation frames were actually displayed.
    auto flatIcons = iconsTape.flatten();
    for (const char *icon : {"ia01-001", "ia01-002", "ia01-003", "ia01-004", "ia01-005", "ia01-006", "ia01-007", "ia01-008", "ia01-009", "ia01-010"})
        EXPECT_CONTAINS(flatIcons, icon); // Check opening hand animation.
    for (const char *icon : {"ia01-011", "ia01-012", "ia01-013", "ia01-014"})
        EXPECT_CONTAINS(flatIcons, icon); // Fingers.
    for (const char *icon : {"ia02-001", "ia02-002", "ia02-003", "ia02-004", "ia02-005"})
        EXPECT_CONTAINS(flatIcons, icon); // Hourglass animation is 10 frames long, we only see the first 5 frames.
}

GAME_TEST(Issues, Issue1454) {
    // Map hotkey doesn't close the map
    game.startNewGame();
    game.tick(1);
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick(1);
    EXPECT_EQ(currentScreenType(), ScreenType::SCREEN_BOOKS);
    EXPECT_EQ(currentBook(), BOOK_MAPS);
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick(1);
    EXPECT_EQ(currentScreenType(), ScreenType::SCREEN_GAME);
    EXPECT_EQ(pGUIWindow_CurrentMenu, nullptr);
}

GAME_TEST(Issues, Issue1457) {
    // Ghost items - able to pick up items across the map
    auto itemsTape = tapes.totalItemCount();
    auto mapItemsTape = tapes.mapItemCount();
    test.playTraceFromTestData("issue_1457.mm7", "issue_1457.json");
    EXPECT_EQ(itemsTape.size(), 1);
    EXPECT_EQ(mapItemsTape.size(), 1);
}

GAME_TEST(Issues, Issue1462) {
    // A hireling could be dark sacrificed again while the first sacrifice was still going on.
    auto hirelingsTape = tapes.totalHirelings();
    auto statusTape = tapes.statusBar();
    auto reputationTape = tapes.reputation();
    startGameWithCookHireling(game);
    test.startTaping();
    game.hoverGuiButton("Game_Hireling1"); // The cook.
    game.tick();
    for (int casterIndex : {0, 1}) {
        game.castQuickSpell(casterIndex, SPELL_DARK_SACRIFICE);
        game.pressAndReleaseButton(BUTTON_LEFT); // Picks the hireling.
        game.tick();
    }
    game.tick(10); // The sacrifice ends.
    EXPECT_EQ(hirelingsTape, tape(1, 0)); // We did sacrifice the last one.
    EXPECT_EQ(statusTape.count("Select Target"), 2); // Sacrifice was cast twice.
    EXPECT_EQ(statusTape.back(), "Spell failed"); // The second cast failed.
    EXPECT_EQ(reputationTape.delta(), 15); // One sacrifice's worth.
}

GAME_TEST(Issues, Issue1464) {
    // Talking to a hireling who was being dark sacrificed crashed the game.
    auto screenTape = tapes.screen();
    auto hirelingsTape = tapes.totalHirelings();
    startGameWithCookHireling(game);
    test.startTaping();
    game.hoverGuiButton("Game_Hireling1"); // The cook.
    game.tick();
    game.castQuickSpell(0, SPELL_DARK_SACRIFICE);
    game.pressAndReleaseButton(BUTTON_LEFT); // Picks the hireling.
    game.tick();
    game.pressGuiButton("Game_Hireling1"); // Tries to talk to him.
    game.tick();
    EXPECT_EQ(hirelingsTape, tape(1)); // He was still there.
    game.tick(10); // The sacrifice ends.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME)); // No SCREEN_NPC_DIALOGUE.
    EXPECT_EQ(hirelingsTape, tape(1, 0)); // We did sacrifice the last one.
}

GAME_TEST(Issues, Issue1466) {
    // Assert in spellbook popups
    auto popupBoxesTape = tapes.popupBoxes();
    auto textTape = tapes.allGUIWindowsText();
    test.playTraceFromTestData("issue_1466.mm7", "issue_1466.json");
    // A popup was shown, and the text was drawn.
    auto flatPopupBoxes = popupBoxesTape.flatten();
    auto flatText = textTape.flatten();
    EXPECT_GT(flatPopupBoxes.size(), 0);
    EXPECT_GT(flatText.filter([](const auto& s) { return s.starts_with("Inferno burns all"); }).size(), 0);
    EXPECT_FALSE(pParty->pCharacters[0].HasSkill(SKILL_FIRE));
    EXPECT_EQ(currentScreenType(), SCREEN_GAME);
}

GAME_TEST(Issues, Issue1467) {
    // Casting Dark Sacrifice on an empty hireling slot crashed the game.
    auto screenTape = tapes.screen();
    auto hirelingsTape = tapes.totalHirelings();
    auto statusTape = tapes.statusBar();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.hoverGuiButton("Game_Hireling2"); // The empty slot, Margaret the Docent is in the first one.
    game.tick();
    game.castQuickSpell(0, SPELL_DARK_SACRIFICE);
    game.pressAndReleaseButton(BUTTON_LEFT); // Picks the empty slot.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Cancels the cast.
    game.tick();
    EXPECT_EQ(hirelingsTape, tape(1)); // Margaret the Docent is still there.
    EXPECT_CONTAINS(statusTape, "Select Target"); // Sacrifice waited for a target.
    EXPECT_MISSES(statusTape, "Spell failed"); // It was canceled, it didn't fail.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME)); // Escape didn't open the menu.
}

GAME_TEST(Issues, Issue1471) {
    // Waiting until dawn didn't recharge Armageddon.
    auto armageddonTape = tapes.custom([] { return pParty->pCharacters[0].uNumArmageddonCasts; });
    auto statusTape = tapes.statusBar();
    auto timeTape = tapes.time();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].uNumArmageddonCasts = 4; // A grandmaster's daily limit.
    test.startTaping();
    game.castQuickSpell(0, SPELL_DARK_ARMAGEDDON);
    game.pressAndReleaseKey(PlatformKey::KEY_R); // Opens the rest menu.
    game.tick();
    game.pressGuiButton("Rest_WaitTillDawn");
    game.tick(35); // The clock runs from 9am to 5am.
    game.goToGame();
    game.castQuickSpell(0, SPELL_DARK_ARMAGEDDON);
    EXPECT_EQ(armageddonTape, tape(4, 0, 1)); // blocked/ reset/ cast
    EXPECT_EQ(statusTape.count("Spell failed"), 1); // Only the first cast failed.
    EXPECT_GT(timeTape.back().toCivilTime().day, timeTape.front().toCivilTime().day); // Time should have passed 3am reset time
    EXPECT_GT(timeTape.back().toCivilTime().hour, 3);
}

GAME_TEST(Issues, Issue1473) {
    // Ethric's Staff drained health from liches and zombies, although its description only promises to drain mortals.
    auto lichHpTape = charTapes.hp(0);
    auto zombieHpTape = charTapes.hp(1);
    auto mortalHpTape = charTapes.hp(2);
    game.startNewGame();

    Character &lich = pParty->pCharacters[0];
    Character &zombie = pParty->pCharacters[1];
    Character &mortal = pParty->pCharacters[2];
    lich.classType = CLASS_LICH;
    zombie.conditions.set(CONDITION_ZOMBIE, pParty->GetPlayingTime());
    for (Character *wielder : {&lich, &zombie, &mortal}) {
        wielder->inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_RELIC_ETHRICS_STAFF));
        wielder->health = wielder->GetMaxHealth() / 2; // Lich and zombie drains stop at half health.
    }

    test.startTaping();
    game.tick(100);

    EXPECT_LT(mortalHpTape.delta(), 0); // Zero would mean that no regeneration tick ran.
    EXPECT_EQ(lichHpTape.delta(), 0);
    EXPECT_EQ(zombieHpTape.delta(), 0);
}

GAME_TEST(Issues, Issue1474) {
    // Wait until dawn ended at 5:02 because every rest frame also added the frame time to the clock.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    auto timeTape = tapes.time();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    ASSERT_EQ(currentScreenType(), SCREEN_REST);
    game.pressGuiButton("Rest_WaitTillDawn");
    game.tick();
    ASSERT_EQ(currentRestType, REST_WAIT);
    for (int i = 0; i < 200 && currentRestType == REST_WAIT; i++)
        game.tick();
    ASSERT_EQ(currentRestType, REST_NONE); // The wait finished on its own.
    game.tick(3); // The rest screen stays open after the wait, the clock must not move.

    EXPECT_EQ(timeTape.back(), Time::fromDays(1) + Duration::fromHours(5)); // A new game starts on day 1 at 9am, so this is day 2 at 5am.
}

GAME_TEST(Issues, Issue1475) {
    // Warlock mana regen from Baby Dragon regens mana for dead characters.
    auto timeTape = tapes.time();
    auto conditionTape = charTapes.condition(3);
    auto hpTape = charTapes.hp(3);
    auto mpTape = charTapes.mp(3);
    test.playTraceFromTestData("issue_1475.mm7", "issue_1475.json", [] {
        EXPECT_EQ(pParty->pCharacters[3].classType, CLASS_WARLOCK);
        EXPECT_TRUE(PartyHasDragon()); // Dragon provides mana regen.
    });
    EXPECT_GT(timeTape.delta(), Duration::fromHours(1));
    EXPECT_EQ(conditionTape, tape(CONDITION_DEAD));
    EXPECT_EQ(hpTape, tape(-44)); // Very dead.
    EXPECT_EQ(mpTape, tape(0)); // No mana regen.
}

GAME_TEST(Issues, Issue1476) {
    // A fireball that exploded next to the party didn't hurt it if there was an invisible wall in between.
    for (auto [position, yaw, pitch] : {std::tuple(Vec3f(15997, 3528, 993), 180, 0), // The shot from the issue, at a house. The fireball explodes on the invisible wall in front of it.
                                        std::tuple(Vec3f(15945, 3528, 993), 0, -45)}) { // From behind that wall. The fireball flies out through it and hits the ground, with the wall in between.
        SCOPED_TRACE(fmt::format("yaw={}", yaw));
        test.prepareForNextTest();
        engine->config->debug.AllMagic.setValue(true);
        engine->config->debug.NoActors.setValue(true); // The fireball would go at a monster in view.
        game.startNewGame();
        for (Character &character : pParty->pCharacters)
            character.health = 100; // Enough to survive the fireball.
        auto hpsTape = charTapes.hps();
        // The last speech stays set after it was played, only the timer says that one is due.
        auto speechTape = tapes.custom([] { return pParty->_delayedReactionTimer ? pParty->_delayedReactionSpeech : SPEECH_NONE; });
        auto spritesTape = tapes.sprites();
        game.teleportTo(MAP_LAND_OF_THE_GIANTS, position, yaw, pitch);
        test.startTaping();
        game.goToGame(); // Close the dialogue with Archibald Ironfist that a new party gets on arrival.
        game.castQuickSpell(0, SPELL_FIRE_FIREBALL);
        game.tick(); // The fireball explodes.
        EXPECT_CONTAINS(spritesTape.flatten(), SPRITE_SPELL_FIRE_FIREBALL_IMPACT);
        EXPECT_EQ(speechTape, tape(SPEECH_NONE, SPEECH_DAMAGED_PARTY)); // The caster reacts to hurting the party.
        EXPECT_LT(hpsTape.delta().max(), 0); // Everyone was hurt.
    }
}

GAME_TEST(Issues, Issue1478) {
    // Invalid sprites are used for hireling left/right buttons in pressed state in dark skin.
    test.loadGameFromTestData("issue_1478.mm7");
    game.tick();
    EXPECT_EQ(pParty->alignment, PartyAlignment_Evil);
    // Check buttons have correct texture set.
    EXPECT_EQ(gui()->root()->findWidget<Button>("Game_QuickReference")->pressedImage()->name(), "ib-m3d-c");
    EXPECT_EQ(gui()->root()->findWidget<Button>("Game_HirelingsLeft")->pressedImage()->name(), "ib-npcld-c");
}

GAME_TEST(Issues, Issue1479) {
    // Crash when identifying Chaos Hydra with ID Monster skill.
    auto expressionTape = charTapes.portrait(2);
    test.playTraceFromTestData("issue_1479.mm7", "issue_1479.json");
    EXPECT_EQ(pParty->pCharacters[2].getActualSkillValue(SKILL_MONSTER_ID).mastery(), MASTERY_GRANDMASTER);
    EXPECT_CONTAINS(expressionTape, PORTRAIT_47); // Reaction to strong monster id.
}

GAME_TEST(Issues, Issue1482) {
    // Regeneration sets HP to 15.
    auto regenTape = charTapes.hasBuff(0, CHARACTER_BUFF_REGENERATION);
    auto hpTape = charTapes.hp(0);
    auto timeTape = tapes.time();
    test.playTraceFromTestData("issue_1482.mm7", "issue_1482.json");
    EXPECT_EQ(regenTape, tape(true));
    EXPECT_EQ(hpTape.delta(), +50); // +50 hp every 5min from GM regeneration buff.
    EXPECT_GT(timeTape.delta(), Duration::fromMinutes(5));
    EXPECT_LT(timeTape.delta(), Duration::fromMinutes(10));
}

GAME_TEST(Issues, Issue1485a) {
    // With regen_stacking on, two regeneration rings heal twice what one does, and two mana rings restore twice the SP.
    // With it off, only one ring of each kind counts.
    for (bool stacking : {true, false}) {
        SCOPED_TRACE(fmt::format("stacking={}", stacking));
        test.prepareForNextTest(1000, RANDOM_ENGINE_MERSENNE_TWISTER); // 1 realtime second per frame.
        engine->config->gameplay.RegenStacking.setValue(stacking);
        auto hpTape = charTapes.hp(0);
        auto mpTape = charTapes.mp(2);
        game.startNewGame();
        Character &fighter = pParty->pCharacters[0];
        Character &caster = pParty->pCharacters[2];
        for (ItemSlot slot : {ITEM_SLOT_RING1, ITEM_SLOT_RING2}) {
            Item regenerationRing(ITEM_EMERALD_RING);
            regenerationRing.specialEnchantment = ITEM_ENCHANTMENT_OF_REGENERATION;
            fighter.inventory.equip(slot, regenerationRing);
            Item manaRing(ITEM_EMERALD_RING);
            manaRing.specialEnchantment = ITEM_ENCHANTMENT_OF_MANA;
            caster.inventory.equip(slot, manaRing);
        }
        fighter.health = 1;
        caster.mana = 0;
        test.startTaping();
        game.tick(10); // Five game minutes, one regeneration tick.

        EXPECT_EQ(hpTape, stacking ? tape(1, 3) : tape(1, 2));
        EXPECT_EQ(mpTape, stacking ? tape(0, 2) : tape(0, 1));
    }
}

GAME_TEST(Issues, Issue1485b) {
    // With regen_stacking on, a Regeneration spell and a regeneration ring add up. With it off, the spell's healing
    // replaces the ring's.
    for (bool stacking : {true, false}) {
        SCOPED_TRACE(fmt::format("stacking={}", stacking));
        test.prepareForNextTest(1000, RANDOM_ENGINE_MERSENNE_TWISTER); // 1 realtime second per frame.
        engine->config->gameplay.RegenStacking.setValue(stacking);
        auto hpTape = charTapes.hp(0);
        game.startNewGame();
        Character &fighter = pParty->pCharacters[0];
        fighter.pCharacterBuffs[CHARACTER_BUFF_REGENERATION].Apply(pParty->GetPlayingTime() + Duration::fromDays(1), MASTERY_NOVICE, 1, 0, 0);
        Item ring(ITEM_EMERALD_RING);
        ring.specialEnchantment = ITEM_ENCHANTMENT_OF_REGENERATION;
        fighter.inventory.equip(ITEM_SLOT_RING1, ring);
        fighter.health = 1;
        test.startTaping();
        game.tick(10); // Five game minutes, one regeneration tick.

        EXPECT_EQ(hpTape, stacking ? tape(1, 7) : tape(1, 6));
    }
}

GAME_TEST(Issues, Issue1489) {
    // Characters couldn't wear boots, helmets, belts, cloaks, gauntlets or amulets after loading a game.
    auto equipmentId = [] (ItemSlot slot) -> ItemId {
        InventoryConstEntry item = pParty->pCharacters[0].inventory.entry(slot);
        return item ? item->itemId : ITEM_NULL;
    };
    auto miscTape = charTapes.haveSkills(SKILL_MISC);
    auto bootTape = tapes.custom([=] { return equipmentId(ITEM_SLOT_BOOTS); });
    auto helmetTape = tapes.custom([=] { return equipmentId(ITEM_SLOT_HELMET); });
    auto beltTape = tapes.custom([=] { return equipmentId(ITEM_SLOT_BELT); });
    auto cloakTape = tapes.custom([=] { return equipmentId(ITEM_SLOT_CLOAK); });
    auto gauntletTape = tapes.custom([=] { return equipmentId(ITEM_SLOT_GAUNTLETS); });
    auto amuletTape = tapes.custom([=] { return equipmentId(ITEM_SLOT_AMULET); });
    game.startNewGame();
    Character &zoltan = pParty->pCharacters[0];
    zoltan.inventory.clear();
    zoltan.inventory.equip(ITEM_SLOT_BOOTS, Item(ITEM_LEATHER_BOOTS));
    zoltan.inventory.equip(ITEM_SLOT_HELMET, Item(ITEM_HORNED_HELM));
    zoltan.inventory.equip(ITEM_SLOT_BELT, Item(ITEM_LEATHER_BELT));
    zoltan.inventory.equip(ITEM_SLOT_CLOAK, Item(ITEM_LEATHER_CLOAK));
    zoltan.inventory.equip(ITEM_SLOT_GAUNTLETS, Item(ITEM_GAUNTLETS));
    zoltan.inventory.equip(ITEM_SLOT_AMULET, Item(ITEM_EYEBALL_AMULET));
    game.loadGame(game.saveGame());
    test.startTaping();
    game.goToInventory(0);
    auto takeOffAndPutOn = [&](Pointi position) {
        for (int i = 0; i < 2; i++) {
            game.pressAndReleaseButton(BUTTON_LEFT, position); // The first click takes the item off, the second one puts it back on.
            game.tick();
        }
    };
    takeOffAndPutOn({528, 299}); // Boots.
    takeOffAndPutOn({561, 65}); // Helmet.
    takeOffAndPutOn({585, 193}); // Belt.
    takeOffAndPutOn({563, 131}); // Cloak.
    game.pressGuiButton("CharacterScreen_Detail"); // The magnifying glass, it shows the gauntlets and the amulet.
    game.tick();
    takeOffAndPutOn({602, 120}); // Gauntlets.
    takeOffAndPutOn({509, 123}); // Amulet.

    EXPECT_EQ(miscTape, tape({true, true, true, true})); // The hidden skill that all six items need.
    EXPECT_EQ(bootTape, tape(ITEM_LEATHER_BOOTS, ITEM_NULL, ITEM_LEATHER_BOOTS)); // All six items were removed and re-equipped.
    EXPECT_EQ(helmetTape, tape(ITEM_HORNED_HELM, ITEM_NULL, ITEM_HORNED_HELM));
    EXPECT_EQ(beltTape, tape(ITEM_LEATHER_BELT, ITEM_NULL, ITEM_LEATHER_BELT));
    EXPECT_EQ(cloakTape, tape(ITEM_LEATHER_CLOAK, ITEM_NULL, ITEM_LEATHER_CLOAK));
    EXPECT_EQ(gauntletTape, tape(ITEM_GAUNTLETS, ITEM_NULL, ITEM_GAUNTLETS));
    EXPECT_EQ(amuletTape, tape(ITEM_EYEBALL_AMULET, ITEM_NULL, ITEM_EYEBALL_AMULET));
}

GAME_TEST(Issues, Issue1492a) {
    // Shift-clicking a monster with no quick spell, or with one that can't target a monster, only asked for a quick
    // spell that can. Without the mana for the quick spell the cast failed. All three should attack. A quick spell
    // that targets monsters is cast when there's mana for it.
    for (auto [spell, mana, cast] : {std::tuple(SPELL_NONE, 100, false),
                                     std::tuple(SPELL_FIRE_TORCH_LIGHT, 100, false),
                                     std::tuple(SPELL_FIRE_FIRE_BOLT, 0, false),
                                     std::tuple(SPELL_FIRE_FIRE_BOLT, 100, true)}) {
        test.prepareForNextTest();
        prepareForShiftClickTest(game, SKILL_FIRE, spell, mana);
        test.startTaping();
        game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY);

        auto hpTape = actorTapes.hp(0);
        auto mpTape = charTapes.mp(0);
        auto soundsTape = tapes.sounds();
        game.pointMouseAtActor(0);
        game.pressAndReleaseButton(BUTTON_LEFT, MOD_SHIFT);
        game.tick();

        EXPECT_LT(hpTape.delta(), 0); // The swing or the spell hit the goblin.
        EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
        EXPECT_MISSES(soundsTape.flatten(), SOUND_spellfail0201);
        if (cast) {
            EXPECT_LT(mpTape.delta(), 0);
            EXPECT_MISSES(soundsTape.flatten(), SOUND_swing_with_blunt_weapon01);
        } else {
            EXPECT_EQ(mpTape.delta(), 0);
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_swing_with_blunt_weapon01);
        }
    }
}

GAME_TEST(Issues, Issue1492b) {
    // Shift-clicking a friendly peasant without a quick spell only asked for one. It should attack, like the quick
    // cast key does.
    prepareForShiftClickTest(game, SKILL_FIRE, SPELL_NONE, 100);
    test.startTaping();
    game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_DUMMY | SPAWN_FRIENDLY);

    auto hpTape = actorTapes.hp(0);
    auto soundsTape = tapes.sounds();
    game.pointMouseAtActor(0);
    game.pressAndReleaseButton(BUTTON_LEFT, MOD_SHIFT);
    game.tick();

    EXPECT_LT(hpTape.delta(), 0); // The swing hit the peasant.
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_swing_with_blunt_weapon01);
    EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
}

GAME_TEST(Issues, Issue1492c) {
    // Shift-clicking a monster underwater with a castable quick spell said that can't be done there. It should
    // attack, like the quick cast key does.
    prepareForShiftClickTest(game, SKILL_FIRE, SPELL_FIRE_FIRE_BOLT, 100);
    game.teleportTo(MAP_SHOALS, Vec3f(-6974, 5435, 225), 90);
    test.startTaping();
    Actor *goblin = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY);

    auto hpTape = actorTapes.hp(goblin->id);
    auto mpTape = charTapes.mp(0);
    auto soundsTape = tapes.sounds();
    game.pointMouseAtActor(goblin->id);
    game.pressAndReleaseButton(BUTTON_LEFT, MOD_SHIFT);
    game.tick();

    EXPECT_LT(hpTape.delta(), 0); // The swing hit the goblin.
    EXPECT_EQ(mpTape.delta(), 0);
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_swing_with_blunt_weapon01);
    EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
}

GAME_TEST(Issues, Issue1492d) {
    // Light spells cost no mana at noon, so a shift-click with Light Bolt as the quick spell should cast it even with
    // no mana left.
    prepareForShiftClickTest(game, SKILL_LIGHT, SPELL_LIGHT_LIGHT_BOLT, 0);
    test.startTaping();

    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    for (int i = 0; i < 3; i++) { // A new game starts at 9am, wait three hours until noon.
        game.pressGuiButton("Rest_Wait1Hour");
        game.tick(2); // An hour of waiting takes two frames.
    }
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    ASSERT_EQ(pParty->uCurrentHour, 12);
    ASSERT_EQ(pParty->uCurrentMinute, 0);
    Actor *goblin = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY);

    auto hpTape = actorTapes.hp(goblin->id);
    auto mpTape = charTapes.mp(0);
    auto soundsTape = tapes.sounds();
    game.pointMouseAtActor(goblin->id);
    game.pressAndReleaseButton(BUTTON_LEFT, MOD_SHIFT);
    game.tick();

    EXPECT_LT(hpTape.delta(), 0); // The Light Bolt hit the goblin.
    EXPECT_EQ(mpTape, tape(0));
    EXPECT_MISSES(soundsTape.flatten(), SOUND_swing_with_blunt_weapon01);
    EXPECT_MISSES(soundsTape.flatten(), SOUND_spellfail0201);
}

GAME_TEST(Issues, Issue1497a) {
    // Shift-clicking an actor with Berserk as the quick spell opened the target picker instead of casting at the
    // clicked actor. Paralyze shared the code path and had the same bug. The S key keeps opening the picker.
    for (auto [spell, buff] : {std::pair(SPELL_MIND_BERSERK, ACTOR_BUFF_BERSERK), std::pair(SPELL_LIGHT_PARALYZE, ACTOR_BUFF_PARALYZED)}) {
        for (bool atActor : {true, false}) {
            test.prepareForNextTest();

            engine->config->debug.NoActors.setValue(true);
            engine->config->debug.AllMagic.setValue(true);
            game.startNewGame();
            test.startTaping();
            prepareForBattleTest();
            engine->config->debug.NoActors.setValue(false);

            game.spawnMonster(pParty->pos + Vec3f(0, 400, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY); // Level 1 with no resistances never resists.

            auto buffTape = actorTapes.hasBuff(0, buff);
            auto pickerTape = tapes.custom([] { return pGUIWindow_CastTargetedSpell != nullptr; });
            if (atActor) {
                game.castQuickSpellAtActor(0, spell, 0);
            } else {
                game.pointMouseAtActor(0);
                game.castQuickSpell(0, spell);
                game.pressAndReleaseButton(BUTTON_LEFT); // Pick the goblin in the picker.
            }
            game.tick(10);
            test.stopTaping();

            EXPECT_EQ(pickerTape, atActor ? tape(false) : tape(false, true, false)); // Only the S key asks.
            EXPECT_EQ(buffTape.frontBack(), tape(false, true)); // Spell landed on the goblin.
        }
    }
}

GAME_TEST(Issues, Issue1497b) {
    // The Arcane Wand of Paralyzing opened the target picker on every shot, unlike every other wand.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    game.spawnMonster(pParty->pos + Vec3f(0, 400, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY); // Level 1 with no resistances never resists.

    Item wand;
    wand.itemId = ITEM_ARCANE_WAND_OF_PARALYZING;
    wand.numCharges = wand.maxCharges = 1;
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, wand);

    auto buffTape = actorTapes.hasBuff(0, ACTOR_BUFF_PARALYZED);
    auto pickerTape = tapes.custom([] { return pGUIWindow_CastTargetedSpell != nullptr; });
    game.pointMouseAtActor(0);
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick(10);
    test.stopTaping();

    EXPECT_EQ(pickerTape, tape(false)); // Target picker never opened.
    EXPECT_EQ(buffTape.frontBack(), tape(false, true)); // The shot paralyzed the goblin under the cursor.
}
