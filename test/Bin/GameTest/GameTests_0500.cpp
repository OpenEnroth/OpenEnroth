#include <algorithm>
#include <array>
#include <cassert>
#include <unordered_set>
#include <string>
#include <tuple>
#include <string_view>
#include <utility>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Arcomage/Arcomage.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/NPCTopics.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"

#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/QuestTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/SaveLoad.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Spells/SpellEnums.h"

#include "Media/MediaPlayer.h"

#include "Library/Platform/Interface/PlatformEnumFunctions.h"

#include "Utility/Lambda.h"
#include "Utility/ScopeGuard.h"

#include "GameTestCommon.h"

static std::initializer_list<CharacterBuff> allPotionBuffs() {
    static constexpr std::initializer_list<CharacterBuff> result = {
        CHARACTER_BUFF_RESIST_AIR,
        CHARACTER_BUFF_BLESS,
        CHARACTER_BUFF_RESIST_BODY,
        CHARACTER_BUFF_RESIST_EARTH,
        CHARACTER_BUFF_RESIST_FIRE,
        CHARACTER_BUFF_HASTE,
        CHARACTER_BUFF_HEROISM,
        CHARACTER_BUFF_RESIST_MIND,
        CHARACTER_BUFF_PRESERVATION,
        CHARACTER_BUFF_SHIELD,
        CHARACTER_BUFF_STONESKIN,
        CHARACTER_BUFF_ACCURACY,
        CHARACTER_BUFF_ENDURANCE,
        CHARACTER_BUFF_INTELLIGENCE,
        CHARACTER_BUFF_LUCK,
        CHARACTER_BUFF_STRENGTH,
        CHARACTER_BUFF_PERSONALITY,
        CHARACTER_BUFF_SPEED,
        CHARACTER_BUFF_RESIST_WATER,
        CHARACTER_BUFF_WATER_WALK
    };
    return result;
}

static void addHireling(NpcProfession profession) {
    assert(pParty->pHirelings[0].name.empty());

    NPCData &hireling = pParty->pHirelings[0];
    hireling.name = "Hireling";
    hireling.profession = profession;
    hireling.flags = NPC_HIRED;
    hireling.canJoin = true; // Every NPC a player can hire has it.
    pParty->pHireling1Name = hireling.name; // A map load takes the name from here. With no name, the hireling is gone.
}

static std::string actorSpriteName(int actorId) {
    // Empty if the actor wasn't drawn, meaningless while a screen like the spellbook hides the world.
    for (int i = 0; i < uNumBillboardsToDraw; i++)
        if (pBillboardRenderList[i].object_pid == Pid::actor(actorId))
            return pBillboardRenderList[i].sprite->name();
    return {};
}

static int prepareForBackgroundTitanTest(EngineController &game, TestController &test) {
    // A new game with a titan far enough from the party to stay a background actor, ready for an armageddon cast.
    prepareForArmageddonTest(game, test);
    return game.spawnMonster(pParty->pos + Vec3f(0, 6500, 0), MONSTER_TITAN_A, SPAWN_DUMMY)->id;
}

// 500

GAME_TEST(Issues, Issue502) {
    // Check that script face animation and voice indexes right characters.
    auto expressionTape = charTapes.portrait(3);
    test.playTraceFromTestData("issue_502.mm7", "issue_502.json");
    EXPECT_CONTAINS(expressionTape, PORTRAIT_NO);
    EXPECT_EQ(pParty->activeCharacterIndex(), 3);
}

GAME_TEST(Issues, Issue503) {
    // Town Portal book didn't pause the game, monsters kept attacking the party while it was open.
    // A monster hits the party, then the party opens the Town Portal book. The clock and the party's hp should freeze.
    test.prepareForNextTest(200, RANDOM_ENGINE_MERSENNE_TWISTER);
    auto timeTape = tapes.custom([] { return std::pair(current_screen_type, pParty->GetPlayingTime()); });
    auto screenHpTape = tapes.custom([] { return std::pair(current_screen_type, pParty->pCharacters[0].health); });
    auto hpTape = charTapes.hp(0);

    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true); // Casts at grandmaster, Town Portal below that fails with hostiles around.
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();

    engine->config->debug.NoActors.setValue(false);
    game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_DWARF_C);
    game.tick(30); // Long enough to walk up and swing a few times.
    game.castSpell(0, SPELL_WATER_TOWN_PORTAL);
    game.tick(30); // The commander swings every couple of seconds.

    auto inBook = [](const auto &pair) { return pair.first == SCREEN_BOOKS; };
    EXPECT_EQ(timeTape.filter(inBook).size(), 1); // The clock stands still.
    EXPECT_EQ(screenHpTape.filter(inBook).size(), 1); // No hits while the book is open.
    EXPECT_LT(hpTape.delta(), 0); // The commander did hit the party.
}

GAME_TEST(Issues, Issue504) {
    // Going to prison didn't recharge hirelings.
    auto yearsTape = tapes.custom([] { return pParty->GetPlayingTime().toYears(); });
    auto heroismTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_HEROISM].Active(); });
    auto usesTape = tapes.custom([] { return pParty->pHirelings[0].hasUsedAbility; });
    auto houseTape = tapes.house();
    game.startNewGame();
    addHireling(NPC_PROFESSION_PIPER);
    pParty->uFine = 100;
    test.startTaping();
    game.teleportTo(MAP_LORD_MARKHAMS_MANOR, Vec3f(0, 100, 0), 90); // In front of the door of Lord Markham's Chamber.
    game.pressGuiButton("Game_Hireling1");
    game.tick();
    game.pressGuiButton("NpcDialogue_Option2"); // Play Tune.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // A throne room sends a party with a fine to prison.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of prison.
    game.tick();
    game.pressGuiButton("Game_Hireling1");
    game.tick();
    game.pressGuiButton("NpcDialogue_Option2"); // Play Tune again.
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_JAIL, HOUSE_INVALID));
    EXPECT_EQ(yearsTape.delta(), +1); // A year spent in prison.
    EXPECT_EQ(heroismTape, tape(false, true, false, true)); // Two casts, before & after prison.
    EXPECT_EQ(usesTape, tape(0, 1, 0, 1)); // Two casts, staying in prison recharges casts.
}

GAME_TEST(Issues, Issue506) {
    // Check that scroll use does not assert.
    auto itemsTape = tapes.totalItemCount();
    auto flyTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_FLY].Active(); });
    test.playTraceFromTestData("issue_506.mm7", "issue_506.json");
    EXPECT_EQ(itemsTape.delta(), -1); // Scroll used up.
    EXPECT_EQ(flyTape, tape(false, true)); // Fly was cast.
}

GAME_TEST(Issues, Issue518a) {
    // Armageddon yeeted the actors way too far into the sky, and they took stops when falling down.
    test.prepareForNextTest(16, RANDOM_ENGINE_MERSENNE_TWISTER); // Armageddon pushes the actors once a frame, so shorter frames throw them higher.
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.NoDamage.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    auto armageddonTape = tapes.custom([] { return pParty->pCharacters[0].uNumArmageddonCasts; });
    test.startTaping();
    Actor *goblin = game.spawnMonster(Vec3f(12552, 7800, 96), MONSTER_GOBLIN_A, SPAWN_DUMMY); // Far enough from the party to stay a background actor, the bug let those recover in midair.
    goblin->hp = 1000; // Survives the spell.
    auto zTape = actorTapes.custom(goblin->id, [] (const Actor &actor) { return actor.pos.z; });
    auto stateTape = actorTapes.custom(goblin->id, [] (const Actor &actor) { return foldIdle(actor.aiState); });
    auto flightTape = actorTapes.custom(goblin->id, [] (const Actor &actor) { return std::pair(actor.aiState, heightAboveFloor(actor)); });
    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(65); // The goblin is thrown up.
    auto speedTape = actorTapes.custom(goblin->id, [] (const Actor &actor) { return actor.velocity.z; });
    game.tick(400); // And falls down.

    EXPECT_EQ(armageddonTape, tape(0, 1)); // +1 armageddon cast.
    EXPECT_GT(zTape.max(), 400); // The goblin did take off.
    EXPECT_LT(zTape.max(), 3600); // Without a limit on the spell's pushes it flew higher than 3700.
    EXPECT_EQ(zTape.back(), 96); // Back on the ground.
    EXPECT_EQ(stateTape, tape(Standing, Thrown, Standing)); // Got up...
    EXPECT_FALSE(flightTape.contains([] (const auto &p) { return p.second > 0 && p.first != Thrown; })); // ...but not in midair, as it did with the bug.
    EXPECT_TRUE(std::ranges::is_sorted(speedTape.filter(_1 != 0), std::ranges::greater())); // Gravity only ever speeds the fall up, and the speed is zero on the ground.
}

GAME_TEST(Issues, Issue518b) {
    // Monsters near the party pursued and attacked it in midair after armageddon threw them, and an attack stopped
    // their fall for a moment.
    prepareForArmageddonTest(game, test);
    int titanId = game.spawnMonster(pParty->pos + Vec3f(0, 1500, 0), MONSTER_TITAN_A, SPAWN_DUMMY)->id;

    auto flightTape = actorTapes.custom(titanId, [] (const Actor &actor) { return std::pair(actor.aiState, heightAboveFloor(actor)); });
    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(60); // Armageddon's push is over, the titan is still flying up.
    auto speedTape = actorTapes.custom(titanId, [] (const Actor &actor) { return actor.velocity.z; });
    game.tick(260); // It falls down and attacks the party.

    EXPECT_GT(flightTape.map([] (const auto &p) { return p.second; }).max(), 100); // Went flying...
    EXPECT_FALSE(flightTape.contains([] (const auto &p) { return p.second > 0 && p.first != Thrown; })); // ...thrown all the way up and down...
    EXPECT_TRUE(std::ranges::is_sorted(speedTape.filter(_1 != 0), std::ranges::greater())); // ...nothing braked its fall...
    EXPECT_TRUE(flightTape.contains([] (const auto &p) {
        return p.first == AttackingRanged1 || p.first == AttackingRanged3 || p.first == AttackingRanged4;
    })); // ...and attacked from the floor, with a missile or one of its two spells.
}

GAME_TEST(Issues, Issue520) {
    // Party should take fall damage
    auto healthTape = tapes.totalHp();
    test.playTraceFromTestData("issue_520.mm7", "issue_520.json");
    EXPECT_LT(healthTape.delta(), 0);
}

GAME_TEST(Issues, Issue521) {
    // 500 endurance leads to asserts in Character::SetRecoveryTime
    auto enduranceTape = charTapes.stat(0, ATTRIBUTE_ENDURANCE);
    auto hpsTape = charTapes.hps();
    auto activeCharTape = tapes.activeCharacterIndex();
    test.playTraceFromTestData("issue_521.mm7", "issue_521.json");
    EXPECT_EQ(enduranceTape, tape(500)); // First char is beefy.
    EXPECT_LT(hpsTape.delta().max(), 0); // All chars took damage.
    EXPECT_EQ(activeCharTape, tape(0)); // First char didn't flinch.
}

GAME_TEST(Issues, Issue527) {
    // Check Cure Disease spell works
    auto diseaseTape = tapes.custom([] { return pParty->pCharacters[0].conditions.has(CONDITION_DISEASE_WEAK); });
    test.playTraceFromTestData("issue_527.mm7", "issue_527.json");
    EXPECT_EQ(diseaseTape, tape(true, false)); // Disease healed!
}

GAME_TEST(Issues, Issue540) {
    // Check that Mass Distortion and Charm without target does not assert
    test.playTraceFromTestData("issue_540.mm7", "issue_540.json");
}

GAME_TEST(Issues, Issue558) {
    // Check that performing alchemy does not cause out of bound access
    test.playTraceFromTestData("issue_558.mm7", "issue_558.json");
    EXPECT_EQ(pParty->pPickedItem.itemId, ITEM_POTION_CURE_WOUNDS);
}

GAME_TEST(Issues, Issue563) {
    // Check that drinking some buff potions does not cause assert
    test.playTraceFromTestData("issue_563.mm7", "issue_563.json");
}

GAME_TEST(Issues, Issue571) {
    // Check that item potion cannot be wastefully applied to unrelated item
    auto itemsTape = tapes.totalItemCount();
    test.playTraceFromTestData("issue_571.mm7", "issue_571.json");
    EXPECT_EQ(itemsTape.delta(), 0);
    EXPECT_NE(pParty->pPickedItem.itemId, ITEM_NULL);
}

GAME_TEST(Issues, Issue573a) {
    // Casting Recharge Item on a fully charged wand took charges away from it.
    game.startNewGame();
    pParty->pCharacters[3].setSkillValue(SKILL_WATER, CombinedSkillValue(4, MASTERY_EXPERT));
    pParty->pCharacters[3].bHaveSpell[SPELL_WATER_RECHARGE_ITEM] = true;
    pParty->pCharacters[3].inventory.clear();
    InventoryEntry wand = pParty->pCharacters[3].inventory.add(Pointi(0, 0), Item(ITEM_WAND_OF_FIRE));
    wand->numCharges = wand->maxCharges = 20;
    auto chargesTape = tapes.custom([&] { return std::pair(wand->numCharges, wand->maxCharges); });
    auto manaTape = charTapes.mp(3);
    auto statusTape = tapes.statusBar();
    test.startTaping();
    game.castSpell(3, SPELL_WATER_RECHARGE_ITEM); // Opens the caster's inventory.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 33); // Casts the spell on the wand.
    game.tick();

    EXPECT_EQ(chargesTape, tape(std::pair(20, 20))); // Make sure we don't lose any charges.
    EXPECT_EQ(manaTape, tape(36, 28)); // Make sure the spell was cast.
    EXPECT_EQ(statusTape.count("Wand already charged!"), 1);
}

GAME_TEST(Issues, Issue573b) {
    // Using a Recharge Item potion on a fully charged wand took charges away from it.
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    InventoryEntry wand = pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_WAND_OF_FIRE));
    wand->numCharges = wand->maxCharges = 20;
    pParty->pCharacters[0].inventory.add(Pointi(1, 0), Item(ITEM_POTION_RECHARGE_ITEM));
    auto chargesTape = tapes.custom([&] { return std::pair(wand->numCharges, wand->maxCharges); });
    auto itemsTape = tapes.totalItemCount();
    auto statusTape = tapes.statusBar();
    test.startTaping();
    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, 62, 33); // Pick up the potion.
    game.tick();
    game.pressButton(BUTTON_RIGHT, 30, 33); // Use it on the wand.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);

    EXPECT_EQ(chargesTape, tape(std::pair(20, 20))); // Make sure we don't lose any charges.
    EXPECT_EQ(itemsTape.delta(), -1); // Make sure the potion was used.
    EXPECT_EQ(statusTape.count("Wand already charged!"), 1);
}

GAME_TEST(Issues, Issue574) {
    // Check that applying recharge item potion produces correct number of charges
    auto itemsTape = tapes.totalItemCount();
    test.playTraceFromTestData("issue_574.mm7", "issue_574.json");
    EXPECT_EQ(itemsTape.delta(), -1); // Minus potion.
    EXPECT_EQ(pParty->pPickedItem.maxCharges, pParty->pPickedItem.numCharges);
}

GAME_TEST(Issues, Issue578) {
    // Check that rest & heal work after waiting
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();

    auto healthTape = tapes.totalHp();
    auto screenTape = tapes.screen();
    auto timeTape = tapes.time();
    test.startTaping();
    game.tick(2);
    // set characters hp to 1 to make sure we can see the effect of rest & heal
    for (auto& character : pParty->pCharacters)
        character.health = 1;
    game.pressAndReleaseKey(PlatformKey::KEY_R); // enter rest menu
    game.tick(2);
    game.pressGuiButton("Rest_Wait1Hour"); // wait for 1 hour
    game.tick(2); // An hour of waiting takes two frames.
    EXPECT_CONTAINS(timeTape, timeTape.back() - Duration::fromHours(1)); // the clock went an hour forward
    game.pressGuiButton("Rest_RestAndHeal"); // rest and heal
    game.tick(2);
    EXPECT_EQ(healthTape.front(), healthTape.back()); // we should be healed
    EXPECT_CONTAINS(healthTape, 4); // and the party was damaged
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_REST)); // and we never left the rest menu
}

GAME_TEST(Issues, Issue587) {
    // Right-clicking an eradicated character's portrait with a potion in hand used to waste the potion. Test both sides
    // of the config option - in vanilla the potion is still drunk, and Character::Heal refuses to heal an eradicated
    // character, so it's simply lost.
    for (bool noPotionsForEradicated : {true, false}) {
        test.prepareForNextTest();
        engine->config->gameplay.NoPotionsForEradicated.setValue(noPotionsForEradicated);

        auto healthTape = charTapes.hp(0);
        auto soundsTape = tapes.sounds();
        auto statusTape = tapes.statusBar();
        game.startNewGame();

        // Eradicating zeroes HP, so the HP we want to watch has to be set after it, not before. 5 is arbitrary, it
        // just has to be below max - at max a potion that wrongly healed the drinker would clamp straight back, and
        // the tape below wouldn't move.
        Character &drinker = pParty->pCharacters[0];
        drinker.SetCondition(CONDITION_ERADICATED, 0);
        drinker.health = 5;
        ASSERT_LT(drinker.health, drinker.GetMaxHealth());

        test.startTaping();
        game.tick(); // Baseline tick records health == 5.

        pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // The eradicated character is given the potion.
        game.tick();

        EXPECT_TRUE(drinker.conditions.has(CONDITION_ERADICATED)); // Still eradicated.
        EXPECT_EQ(healthTape, tape(5)); // Heal() is a no-op on an eradicated character either way.
        if (noPotionsForEradicated) {
            EXPECT_EQ(pParty->pPickedItem.itemId, ITEM_POTION_CURE_WOUNDS); // Potion wasn't consumed.
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
            EXPECT_CONTAINS(statusTape, "That player is Eradicated");
        } else {
            EXPECT_EQ(pParty->pPickedItem.itemId, ITEM_NULL); // Vanilla drinks the potion, to no effect.
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_drink);
        }
    }
}

GAME_TEST(Issues, Issue598) {
    // Assert when accessing character inventory from the shop screen
    auto screenTape = tapes.screen();
    test.playTraceFromTestData("issue_598.mm7", "issue_598.json");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY));
}

// 600

GAME_TEST(Issues, Issue601) {
    // Using the skill of a Master Healer hireling asserted.
    auto conditionsTape = charTapes.conditions();
    auto hpTape = charTapes.hps();
    game.startNewGame();
    addHireling(NPC_PROFESSION_MASTER_HEALER);
    std::array<Condition, 4> conditions = {CONDITION_SLEEP, CONDITION_CURSED, CONDITION_FEAR, CONDITION_DEAD};
    for (int i = 0; i < 4; i++) {
        pParty->pCharacters[i].health = 10;
        pParty->pCharacters[i].SetCondition(conditions[i], 0);
    }
    test.startTaping();
    game.pressGuiButton("Game_Hireling1");
    game.tick();
    game.pressGuiButton("NpcDialogue_Option2"); // Heal Party.
    game.tick();
    EXPECT_EQ(conditionsTape, tape({CONDITION_SLEEP, CONDITION_CURSED, CONDITION_FEAR, CONDITION_DEAD},
                                   {CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD}));
    EXPECT_EQ(hpTape, tape({10, 10, 10, 0}, {45, 39, 35, 22}));
}

GAME_TEST(Issues, Issue608) {
    // A hired Gate Master's Town Portal cost the first character mana, and he could cast it again on the same day.
    auto manaTape = charTapes.mps();
    auto usesTape = tapes.custom([] { return pParty->pHirelings[0].hasUsedAbility; });
    auto mapTape = tapes.map();
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    addHireling(NPC_PROFESSION_GATE_MASTER);
    pParty->pCharacters[0].mana = 50; // More than Town Portal costs.
    pParty->_questBits[QBIT_TOWN_PORTAL_TO_ERATHIA] = true;
    test.startTaping();
    game.pressGuiButton("Game_Hireling1");
    game.tick();
    EXPECT_CONTAINS_ALL(textTape.back(), tape("More Information", "Dismiss Hireling", "Gate to Town"));
    game.pressGuiButton("NpcDialogue_Option2"); // Gate to Town.
    game.tick(2); // The dialogue closes, then the Town Portal book opens.
    game.pressGuiButton("TownPortalBook_Marker2"); // Erathia.
    game.skipLoadingScreen();
    game.pressGuiButton("Game_Hireling1");
    game.tick();
    EXPECT_CONTAINS_ALL(textTape.back(), tape("More Information", "Dismiss Hireling"));
    EXPECT_MISSES(textTape.back(), "Gate to Town"); // He won't cast it again on the same day.
    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_ERATHIA));
    EXPECT_EQ(manaTape, tape({50, 0, 22, 36}));
    EXPECT_EQ(usesTape, tape(0, 1));
}

GAME_TEST(Issues, Issue611) {
    // Heal and reanimate dont work
    test.playTraceFromTestData("issue_611.mm7", "issue_611.json");
    // expect chars to be healed and zombies
    EXPECT_EQ(pParty->pCharacters[0].health, 45);
    EXPECT_EQ(pParty->pCharacters[1].health, 39);
    EXPECT_EQ(pParty->pCharacters[2].conditions.has(CONDITION_ZOMBIE), true);
    EXPECT_EQ(pParty->pCharacters[3].conditions.has(CONDITION_ZOMBIE), true);
}

GAME_TEST(Issues, Issue613) {
    // A hired Chef or Cook refused to cook when the party had 13 food. They should cook up to 14.
    for (NpcProfession profession : {NPC_PROFESSION_CHEF, NPC_PROFESSION_COOK}) {
        SCOPED_TRACE(fmt::format("profession={}", std::to_underlying(profession)));
        test.prepareForNextTest();
        auto foodTape = tapes.food();
        auto usesTape = tapes.custom([] { return pParty->pHirelings[0].hasUsedAbility; });
        game.startNewGame();
        addHireling(profession);
        pParty->SetFood(13);
        test.startTaping();
        game.pressGuiButton("Game_Hireling1");
        game.tick();
        game.pressGuiButton("NpcDialogue_Option2"); // Prepare Feast for the Chef, Prepare Meal for the Cook.
        game.tick();
        EXPECT_EQ(foodTape, tape(13, 14));
        EXPECT_EQ(usesTape, tape(0, 1));
    }
}

GAME_TEST(Issues, Issue615a) {
    // Clicking a character's portrait should make that character active.
    auto activeCharTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    game.tick();
    for (int portrait : {4, 2, 3, 1}) {
        game.pressGuiButton(fmt::format("Game_Character{}", portrait)); // Click on a character who isn't active.
        game.tick();
    }
    EXPECT_EQ(activeCharTape, tape(0, 3, 1, 2, 0));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME)); // Clicking the active character's portrait would have opened the character screen.
}

GAME_TEST(Issues, Issue615b) {
    // Assert when clicking on character portrait when no active character is present.
    auto activeCharTape = tapes.activeCharacterIndex();
    test.playTraceFromTestData("issue_615b.mm7", "issue_615b.json");
    EXPECT_EQ(activeCharTape.frontBack(), tape(0, 3));
}

GAME_TEST(Issues, Issue625) {
    // Every character getting club at the start of the game
    game.startNewGame();
    EXPECT_FALSE(pParty->hasItem(ITEM_CLUB));
}

GAME_TEST(Issues, Issue624) {
    // Test that key repeating works.
    game.startNewGame();

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(2);
    game.doubleClickGuiButton("SaveMenu_Slot0"); // Double click starts the name input.
    game.tick(1);

    for (int i = 0; i < 5; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
    }

    EXPECT_EQ(keyboardInputHandler->GetTextInput(), "aaaaa");

    game.pressKey(PlatformKey::KEY_BACKSPACE);
    game.tick();
    for (int i = 0; i < 4; i++) {
        game.pressAutoRepeatedKey(PlatformKey::KEY_BACKSPACE);
        game.tick();
    }

    EXPECT_EQ(keyboardInputHandler->GetTextInput(), "");
}

GAME_TEST(Issues, Issue626) {
    // Last loaded save is not remembered
    ufs->remove("saves");
    EXPECT_FALSE(ufs->exists("saves"));

    game.startNewGame();

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(10);
    game.doubleClickGuiButton("SaveMenu_Slot0"); // Double click starts the name input.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_0);
    game.tick(2);
    game.pressGuiButton("SaveMenu_Save");
    game.tick(10);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(10);
    game.pressGuiButton("SaveMenu_Slot1");
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1);
    game.tick(2);
    game.pressGuiButton("SaveMenu_Save");
    game.tick(10);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(3);
    game.pressGuiButton("LoadMenu_Slot1");
    game.tick(2);
    game.pressGuiButton("LoadMenu_Load");
    game.tick(2);
    game.skipLoadingScreen();
    game.tick(2);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(3);

    EXPECT_EQ(saveLoadMenu()->selectedSlot().fileName, engine->_lastLoadedSaveFileName); // Last loaded save is pre-selected.
}

GAME_TEST(Issues, Issue645) {
    // Characters does not enter unconscious state
    auto conditionsTape = charTapes.conditions();
    test.playTraceFromTestData("issue_645.mm7", "issue_645.json");
    EXPECT_EQ(conditionsTape.frontBack(), tape({CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD},
                                               {CONDITION_UNCONSCIOUS, CONDITION_GOOD, CONDITION_UNCONSCIOUS, CONDITION_UNCONSCIOUS}));
}

GAME_TEST(Issues, Issue651) {
    // array subscript out of range
    test.playTraceFromTestData("issue_651.mm7", "issue_651.json");
    // check for valid pids
    for (auto &obj : pSpriteObjects) {
        ObjectType castertype = obj.spell_caster_pid.type();
        int casterid = obj.spell_caster_pid.id();
        if (castertype == OBJECT_Actor)
            EXPECT_TRUE(casterid < pActors.size());
    }
}

GAME_TEST(Issues, Issue661) {
    // HP/SP regen from items is too high.
    auto timeTape = tapes.time();
    auto healthTape = charTapes.hp(0);
    auto manaTape = charTapes.mp(0);
    test.playTraceFromTestData("issue_661.mm7", "issue_661.json");

    // Actual # of 5-min ticks hit is 12.
    Duration interval = Duration::fromMinutes(5);
    Duration firstTick = timeTape.front().toDurationSinceSilence().roundedUp(interval);
    Duration lastTick = timeTape.back().toDurationSinceSilence().roundedDown(interval);
    EXPECT_EQ((lastTick - firstTick) / interval + 1, 12);

    // One item that heals hp, three items heal mana.
    EXPECT_EQ(healthTape.delta(), +12);
    EXPECT_EQ(manaTape.delta(), +3 * 12);
}

GAME_TEST(Issues, Issue662) {
    // "of Air magic" should give floor(skill / 2) skill level bonus (like all other such bonuses)
    test.loadGameFromTestData("issue_662.mm7");
    EXPECT_EQ(pParty->pCharacters[3].pActiveSkills[SKILL_AIR], CombinedSkillValue(6, MASTERY_EXPERT));
    EXPECT_EQ(pParty->pCharacters[3].GetItemsBonus(ATTRIBUTE_SKILL_AIR), 3);
    pParty->pCharacters[3].pActiveSkills[SKILL_AIR] = CombinedSkillValue(5, MASTERY_EXPERT);
    EXPECT_EQ(pParty->pCharacters[3].GetItemsBonus(ATTRIBUTE_SKILL_AIR), 2);
}

GAME_TEST(Issues, Issue663) {
    // Cant switch between inactive char inventory in chests
    auto screenTape = tapes.screen();
    test.playTraceFromTestData("issue_663.mm7", "issue_663.json");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST, SCREEN_CHEST_INVENTORY));
    // should switch to char 2 inv
    EXPECT_EQ(pParty->activeCharacterIndex(), 1);
    EXPECT_GT(pParty->activeCharacter().timeToRecovery, 0_ticks);
}

GAME_TEST(Issues, Issue664) {
    // Party sliding down shallow slopes outdoors
    test.playTraceFromTestData("issue_664.mm7", "issue_664.json");
    // shouldnt move
    EXPECT_EQ(pParty->pos.x, 7323);
    EXPECT_EQ(pParty->pos.y, 10375);
    EXPECT_EQ(pParty->pos.z, 309);
}

GAME_TEST(Issues, Issue673a) {
    // Giving the false Riverstride plans to the Elf King changed the reputation once per character.
    auto reputationTape = tapes.reputation();
    auto plansTape = tapes.totalItemCount(ITEM_MESSAGE_FALSE_RIVERSTRIDE_PLANS);
    auto plansGivenTape = tapes.questBit(QBIT_FALSE_RIVERSTRIDE_PLANS_GIVEN);
    game.startNewGame();
    pParty->_questBits.set(QBIT_HARMONDALE_REBUILT); // The guards let the party into the throne room.
    pParty->pCharacters[0].inventory.add(Item(ITEM_MESSAGE_FALSE_RIVERSTRIDE_PLANS));
    game.teleportTo(MAP_CASTLE_NAVAN, Vec3f(-3360, 10710, -1541), 90); // In front of the throne room.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(2);
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Take the quest.
    game.tick(2);
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Hand over the plans.
    game.tick(2);
    test.stopTaping();

    EXPECT_EQ(plansTape, tape(1, 0));
    EXPECT_EQ(plansGivenTape, tape(false, true));
    EXPECT_EQ(reputationTape.delta(), +5);
}

GAME_TEST(Issues, Issue673b) {
    // Giving the Big Tapestry to Niles Stantley changed the reputation once per character.
    auto reputationTape = tapes.reputation();
    auto tapestryTape = tapes.totalItemCount(ITEM_BIG_TAPESTRY);
    auto finishedTape = tapes.questBit(QBIT_MALWICK_QUESTS_FINISHED);
    game.startNewGame();
    pParty->_questBits.set(QBIT_MALWICK_FIREBALL_WAND_ACCEPTED);
    pParty->_questBits.set(QBIT_MERCENARY_GUILD_VISIT_ACTIVE); // Niles meets the party at the guild door.
    pParty->_questBits.set(QBIT_LIGHT_PATH); // He offers the quest only once a path is chosen.
    pParty->pCharacters[0].inventory.add(Item(ITEM_BIG_TAPESTRY));
    game.teleportTo(MAP_TATALIA, Vec3f(17920, 16652, 3120), 90); // In front of the Mercenary Guild.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(2);
    game.pressGuiButton("NpcDialogue_Option0"); // Take the quest.
    game.tick(2);
    game.pressGuiButton("NpcDialogue_Option0"); // Hand over the tapestry.
    game.tick(2);
    test.stopTaping();

    EXPECT_EQ(tapestryTape, tape(1, 0));
    EXPECT_EQ(finishedTape, tape(false, true));
    EXPECT_EQ(reputationTape.delta(), +5);
}

GAME_TEST(Issues, Issue673c) {
    // Reporting the troglodytes under Stone City killed to Spark Burnkindle changed the reputation once per character.
    auto reputationTape = tapes.reputation();
    auto questTape = tapes.questBit(QBIT_STONE_CITY_TROGLODYTES_ACTIVE);
    auto experienceTape = tapes.totalExperience();
    game.startNewGame();
    game.teleportTo(MAP_STONE_CITY, Vec3f(3904, -3334, -5), 270); // In front of Spark's house.
    for (Actor &actor : pActors)
        if (monsterTypeForMonsterId(actor.monsterInfo.id) == MONSTER_TYPE_TROGLODYTE)
            Actor::Die(actor.id);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(2);
    game.pressGuiButton("House_Npc0"); // Spark Burnkindle.
    game.tick(2);
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Take the quest.
    game.tick(2);
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Report the troglodytes killed.
    game.tick(2);
    test.stopTaping();

    EXPECT_EQ(questTape, tape(false, true, false));
    EXPECT_EQ(experienceTape.delta(), 4 * 5000); // Experience belongs to each character, so all four get it.
    EXPECT_EQ(reputationTape.delta(), -10);
}

GAME_TEST(Issues, Issue673d) {
    // Reporting the griffins killed to Seth Drakkson changed the reputation once per character.
    auto reputationTape = tapes.reputation();
    auto questTape = tapes.questBit(QBIT_GRIFFINS_ACTIVE);
    game.startNewGame();
    pParty->_questBits.set(QBIT_DARK_PATH); // Seth offers the quest only on the dark path.
    for (MapId map : {MAP_ERATHIA, MAP_BRACADA_DESERT}) {
        game.teleportTo(map, Vec3f(0, 0, 0), 0);
        for (Actor &actor : pActors)
            if (monsterTypeForMonsterId(actor.monsterInfo.id) == MONSTER_TYPE_GRIFFIN)
                Actor::Die(actor.id);
    }
    game.teleportTo(MAP_DEYJA, Vec3f(-19150, 14456, 0), 180); // In front of Slicer's house.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(2);
    game.pressGuiButton("House_Npc1"); // Seth Drakkson.
    game.tick(2);
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Take the quest.
    game.tick(2);
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Report the griffins killed.
    game.tick(2);
    test.stopTaping();

    EXPECT_EQ(questTape, tape(false, true, false));
    EXPECT_EQ(reputationTape.delta(), -10);
}

GAME_TEST(Issues, Issue674) {
    // Map timers didn't run, so the well on Emerald Island that gives gold once a week never gave it again.
    auto goldTape = tapes.gold();
    auto statusTape = tapes.statusBar();
    auto drink = [&] {
        pParty->SetGold(200); // The well only pays when the party has no more than this.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Drink from the well.
        game.tick();
    };
    auto rest = [&] (int count) { // Each rest is 8 hours.
        for (int i = 0; i < count; i++)
            game.restAndHeal();
    };
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    pParty->SetFood(100); // Enough for a week of rests.
    pParty->pCharacters[0]._stats[ATTRIBUTE_LUCK] = 15; // The well only pays a lucky character.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13584, 7200, 96), 90); // Next to the well.
    game.tick(20); // One game minute. Weekly timers fire 30 game seconds into a first visit, which would refill the well after the first drink.
    drink();
    EXPECT_EQ(goldTape, tape(200, 1200)); // The well pays 1000 gold.
    rest(20); // 6 days and 16 hours.
    drink();
    EXPECT_EQ(goldTape, tape(200, 1200, 200)); // Too early, the well is still empty.
    EXPECT_EQ(statusTape.count("Refreshing!"), 1); // That's what an empty well says.
    rest(1); // That makes it a week.
    drink();
    EXPECT_EQ(goldTape, tape(200, 1200, 200, 1200)); // The well pays again.
}

GAME_TEST(Issues, Issue675) {
    // generateItem used to generate invalid enchantments outside of the [0, 24] range in some cases.
    // Also, generateItem used to assert.
    std::initializer_list<ItemTreasureLevel> levels = {
        ITEM_TREASURE_LEVEL_1, ITEM_TREASURE_LEVEL_2, ITEM_TREASURE_LEVEL_3,
        ITEM_TREASURE_LEVEL_4, ITEM_TREASURE_LEVEL_5, ITEM_TREASURE_LEVEL_6
    };

    std::unordered_set<Attribute> generatedEnchantments;

    Item item;
    for (int i = 0; i < 300; i++) {
        for (ItemTreasureLevel level : levels) {
            pItemTable->generateItem(level, RANDOM_ITEM_ANY, &item);
            if (isPotion(item.itemId)) {
                EXPECT_GE(item.potionPower, 1);
                EXPECT_FALSE(item.standardEnchantment);
            } else {
                EXPECT_EQ(item.potionPower, 0);
                if (item.standardEnchantment) {
                    EXPECT_GE(*item.standardEnchantment, ATTRIBUTE_FIRST_ENCHANTABLE);
                    EXPECT_LE(*item.standardEnchantment, ATTRIBUTE_LAST_ENCHANTABLE);
                    generatedEnchantments.insert(*item.standardEnchantment);
                }
            }
        }
    }

    EXPECT_EQ(generatedEnchantments.size(), 24); // All possible enchantments can be generated.
}

GAME_TEST(Issues, Issue676) {
    // Jump spell doesn't work
    test.playTraceFromTestData("issue_676.mm7", "issue_676.json");
    EXPECT_EQ(pParty->pos.toInt(), Vec3i(12040, 11735, 900));
}

GAME_TEST(Issues, Issue677) {
    // Haste doesn't impose weakness after it ends
    auto hasteTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_HASTE].Active(); });
    auto conditionsTape = charTapes.conditions();
    test.playTraceFromTestData("issue_677.mm7", "issue_677.json");
    EXPECT_EQ(hasteTape, tape(true, false));
    EXPECT_EQ(conditionsTape, tape({CONDITION_GOOD, CONDITION_CURSED, CONDITION_GOOD, CONDITION_GOOD},
                                   {CONDITION_WEAK, CONDITION_WEAK, CONDITION_WEAK, CONDITION_WEAK}));
}

GAME_TEST(Issues, Issue679) {
    // The stables took the fare before autosaving, so loading the autosave after a ride lost the gold.
    auto mapTape = tapes.map();
    auto goldTape = tapes.gold();
    game.startNewGame();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-5858, 10324, 0), 0); // In front of the J.V.C Corral.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(2);
    game.pressGuiButton("HouseDialogue_Option0"); // Two days to Erathia.
    game.skipLoadingScreen();
    game.loadGame(ufs->read("saves/autosave.mm7"));

    EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_ERATHIA, MAP_HARMONDALE));
    EXPECT_EQ(goldTape, tape(200, 150, 200));
}

GAME_TEST(Issues, Issue680) {
    // Chest items duplicate sometimes
    auto chestItemsCount = tapes.custom([] { return vChests[4].inventory.size(); });
    test.playTraceFromTestData("issue_680.mm7", "issue_680.json");
    EXPECT_EQ(chestItemsCount.front(), chestItemsCount.back()); // Make sure we havent gained any duplicates.
    EXPECT_GE(chestItemsCount.size(), 2); // And that items were added and removed.
}

GAME_TEST(Issues, Issue681) {
    // Jumping while running forward took the party through the roof in Tidewater Caverns, onto the upper level.
    auto zTape = tapes.custom([] { return pParty->pos.z; });
    auto airborneTape = tapes.custom([] { return pParty->isAirborne(); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_TIDEWATER_CAVERNS, Vec3f(-463, 5509, 640), 42); // Right below the upper level.
    test.startTaping();
    game.pressKey(PlatformKey::KEY_UP); // Run forward.
    game.pressAndReleaseKey(PlatformKey::KEY_X); // Jump.
    game.tick(20); // The party jumps, lands and runs on.

    EXPECT_CONTAINS(airborneTape, true); // The party jumped.
    EXPECT_LT(zTape.max(), 990); // The floor of the upper level is just above this.
}

GAME_TEST(Issues, Issue689) {
    // Testing that clicking on load game scroll is not crashing the game then there's small amount of saves present.
    ufs->remove("saves");
    EXPECT_FALSE(ufs->exists("saves"));

    game.startNewGame();

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(10);
    game.doubleClickGuiButton("SaveMenu_Slot0"); // Double click starts the name input.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_0);
    game.tick(2);
    game.pressGuiButton("SaveMenu_Save");
    game.tick(10);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(3);
    game.pressGuiButton("LoadMenu_Scroll"); // Should not crash.
    game.tick(2);
    game.pressGuiButton("LoadMenu_Slot0");
    game.tick(2);
    game.pressGuiButton("LoadMenu_Load");
    game.tick(2);
    game.skipLoadingScreen();
    game.tick(2);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressGuiButton("GameMenu_Quit");
    game.tick(2);
    game.pressGuiButton("GameMenu_Quit");
    game.tick(10);
    game.pressGuiButton("MainMenu_LoadGame"); // Should not crash because of last loaded save
    game.tick(10);
    game.pressGuiButton("LoadMenu_Scroll"); // Should not crash
}

GAME_TEST(Issues, Issue691) {
    // Test that hitting escape when in transition window does not crash
    auto screenTape = tapes.screen();
    test.playTraceFromTestData("issue_691.mm7", "issue_691.json");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION, SCREEN_GAME));
}

// 700

GAME_TEST(Issues, Issue700) {
    // Test that event check for killed monsters work
    auto goldTape = tapes.gold();
    test.playTraceFromTestData("issue_700.mm7", "issue_700.json");
    EXPECT_EQ(goldTape, tape(21541));
}

GAME_TEST(Issues, Issue720) {
    // Test that quest book is opening fine
    test.playTraceFromTestData("issue_720.mm7", "issue_720.json");
    EXPECT_EQ(current_screen_type, SCREEN_BOOKS);
    EXPECT_EQ(pGUIWindow_CurrentMenu->eWindowType, WINDOW_QUEST_BOOK);
}

GAME_TEST(Issues, Issue724) {
    // Test that item potion can be applied to equipped items.
    auto hardenedTape = tapes.custom([] { return !!(pParty->pCharacters[3].inventory.entry(ITEM_SLOT_MAIN_HAND)->flags & ITEM_HARDENED); });
    test.playTraceFromTestData("issue_724.mm7", "issue_724.json");
    EXPECT_EQ(hardenedTape, tape(false, true));
}

GAME_TEST(Issues, Issue728) {
    // Mousing over a wall with an event that isn't in the map's script crashed the game.
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    game.teleportTo(MAP_BARROW_VII, Vec3f(129, -1161, 0), 333); // In front of a wall with an event that the map's script doesn't have.
    ASSERT_EQ(pIndoor->faces[270].eventId, 453); // A wall without an event has no hint to look up.
    ASSERT_FALSE(engine->_localEventMap.hasEvent(453));
    game.pointMouseAtFace(270);
    test.startTaping();
    game.tick();
    EXPECT_EQ(statusTape, tape("")); // Hovering says nothing.
}

GAME_TEST(Issues, Issue730) {
    // Thrown items are throwing a party of their own
    test.playTraceFromTestData("issue_730.mm7", "issue_730.json");
    for (size_t i = 0; i < pSpriteObjects.size(); ++i)
        EXPECT_EQ(pSpriteObjects[i].vVelocity.toInt(), Vec3i(0, 0, 0));
}

GAME_TEST(Issues, Issue735a) {
    // Trace-only test: battle with ~60 monsters in a dungeon.
    test.playTraceFromTestData("issue_735a.mm7", "issue_735a.json");
}

GAME_TEST(Issues, Issue735b) {
    // Trace-only test: battle with over 30 monsters in the open.
    test.playTraceFromTestData("issue_735b.mm7", "issue_735b.json");
}

GAME_TEST(Issues, Issue735c) {
    // Trace-only test: entering the dragon cave on Emerald Isle, hugging the walls and shooting fireballs.
    // Checking location names explicitly so that we'll notice if party misses cave entrance after retracing.
    auto mapTape = tapes.map();
    test.playTraceFromTestData("issue_735c.mm7", "issue_735c.json");
    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_DRAGONS_LAIR)); // Emerald Isle -> Dragon's cave.
}

GAME_TEST(Issues, Issue735d) {
    // Trace-only test: turn-based battle with ~60 monsters in a dungeon, casting poison cloud.
    auto turnBasedTape = tapes.turnBasedMode();
    test.playTraceFromTestData("issue_735d.mm7", "issue_735d.json");
    EXPECT_EQ(turnBasedTape, tape(false, true, false));
}

GAME_TEST(Issues, Issue741) {
    // Game crashing when walking into a wall in Temple of the moon
    test.playTraceFromTestData("issue_741.mm7", "issue_741.json");
    EXPECT_NE(pBLVRenderParams->uPartySectorID, 0);
}

GAME_TEST(Issues, Issue742) {
    // A party made after pressing Clear in party creation started without the six quests that a new game begins with.
    // The default party had them.
    auto quests = tape(QBIT_EMERALD_ISLAND_RED_POTION_ACTIVE, QBIT_EMERALD_ISLAND_SEASHELL_ACTIVE, QBIT_EMERALD_ISLAND_LONGBOW_ACTIVE,
                       QBIT_EMERALD_ISLAND_FLOOR_TILE_ACTIVE, QBIT_EMERALD_ISLAND_LUTE_ACTIVE, QBIT_EMERALD_ISLAND_HAT_ACTIVE);
    for (bool clear : {false, true}) {
        SCOPED_TRACE(fmt::format("clear={}", clear));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto textTape = tapes.allGUIWindowsText();
        auto goldTape = tapes.gold();
        auto foodTape = tapes.food();
        auto luckTape = charTapes.stats(ATTRIBUTE_LUCK);
        auto questsTape = tapes.custom([] {
            std::vector<QuestBit> result;
            std::ranges::copy_if(pParty->_questBits.indices(), std::back_inserter(result), [](QuestBit bit) { return pParty->_questBits[bit]; });
            return result;
        });
        auto press = [&](std::string_view id) {
            game.pressGuiButton(id);
            game.tick();
        };
        game.pressGuiButton("MainMenu_NewGame");
        game.tick(2);
        test.startTaping();
        if (clear) {
            press("PartyCreation_Clear"); // Takes back the spent points and the picked skills. The game doesn't start until all points are spent and everyone has four skills.
            game.pressAndReleaseKey(PlatformKey::KEY_DOWN); // Selects intellect. Might can't take all of the points.
            game.tick();
            for (int i = 0; i < 4; i++) {
                game.pressAndReleaseKey(platformKeyForDigit(i + 1)); // Selects the character.
                game.tick();
                press("PartyCreation_AvailableSkill0"); // Picks the two skills that are missing.
                press("PartyCreation_AvailableSkill1");
                for (int j = 0; j < 14; j++)
                    press("PartyCreation_Plus"); // Raises intellect as far as it goes, or until there are no points left.
            }
        }
        game.pressGuiButton("PartyCreation_OK");
        game.skipLoadingScreen();
        game.pressAndReleaseKey(PlatformKey::KEY_Q); // Opens the quest book.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_RIGHT); // To the second page.
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_PARTY_CREATION, SCREEN_GAME, SCREEN_BOOKS));
        EXPECT_EQ(luckTape.back(), clear ? tape(9, 9, 9, 9) : tape(7, 13, 7, 7)); // Clear takes back the default party's changes to luck.
        EXPECT_EQ(goldTape, tape(200));
        EXPECT_EQ(foodTape, tape(7));
        EXPECT_EQ(questsTape, tape(quests)); // These six and no others.
        auto texts = textTape.flatten();
        for (QuestBit quest : pQuestTable.indices())
            if (!pQuestTable[quest].empty())
                EXPECT_EQ(texts.contains(pQuestTable[quest]), quests.contains(quest)) << pQuestTable[quest]; // The quest book shows the same six.
    }
}

GAME_TEST(Issues, Issue746) {
    // Clicking a wall, or pressing Space in front of it, didn't show the "Nothing here" message when the wall's event
    // isn't in the map's script.
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_BARROW_VII, Vec3f(129, -1161, 0), 333); // In front of a wall with an event that the map's script doesn't have.
    ASSERT_EQ(pIndoor->faces[270].eventId, 453); // A wall without an event says "Nothing here" too.
    ASSERT_FALSE(engine->_localEventMap.hasEvent(453));
    game.pointMouseAtFace(270);
    test.startTaping();
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT); // Click the wall.
    game.tick(22); // The message goes away.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Try the wall with the keyboard.
    game.tick(22); // The message goes away again.
    EXPECT_EQ(statusTape, tape("", "Nothing here", "", "Nothing here", ""));
}

GAME_TEST(Issues, Issue755) {
    // Casting Reanimate on a dead monster crashed the game.
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    engine->config->debug.NoActors.setValue(false);
    int goblinId = game.spawnMonster(pParty->pos + Vec3f(0, 500, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY)->id;
    auto stateTape = actorTapes.aiState(goblinId);
    auto hostilityTape = actorTapes.custom(goblinId, [] (const Actor &actor) { return actor.monsterInfo.hostilityType; });
    auto spriteTape = tapes.custom([&] { return std::pair(pActors[goblinId].aiState, actorSpriteName(goblinId)); });

    game.castQuickSpellAtActor(0, SPELL_FIRE_FIRE_BOLT, goblinId);
    game.tick(10); // The goblin falls.
    game.castSpell(1, SPELL_DARK_REANIMATE);
    game.pointMouseAtActor(goblinId);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(11); // The goblin plays its death backwards and gets up.

    ASSERT_EQ(stateTape.filter(_1 == Dying || _1 == Dead || _1 == Rising), tape(Dying, Dead, Rising));
    EXPECT_TRUE(stateTape.back() == Standing || stateTape.back() == Tethered); // Back on its feet, which of the two is an AI roll.
    EXPECT_EQ(hostilityTape, tape(HOSTILITY_LONG, HOSTILITY_FRIENDLY)); // Reanimate raised it on the party's side.
    auto spritesWhile = [&] (AIState state) {
        return spriteTape.filter([&] (const auto &sample) { return sample.first == state; }).map([] (const auto &sample) { return sample.second; });
    };
    ASSERT_EQ(spritesWhile(Dying), tape("m246na0", "m246nb0", "m246nc0", "m246da0", "m246db0", "m246dc0", "m246xa0", "m246dc0")); // Every frame outlasts a game frame, so the tape has them all.
    EXPECT_EQ(spritesWhile(Rising), spritesWhile(Dying).reverse());
}

GAME_TEST(Issues, Issue760) {
    // Check that mixing potions when character inventory is full does not discard empty bottle
    auto itemsTape = tapes.totalItemCount();
    test.playTraceFromTestData("issue_760.mm7", "issue_760.json");
    EXPECT_EQ(itemsTape.delta(), 0);
    EXPECT_EQ(pParty->pPickedItem.itemId, ITEM_POTION_BOTTLE);
}

GAME_TEST(Issues, Issue773) {
    // A monster that cast Bless got Stone Skin.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    int id = game.spawnMonster(pParty->pos + Vec3f(0, 1000, 0), MONSTER_FIGHTER_PLATE_A, SPAWN_STATIONARY)->id; // Casts Bless and Heroism.
    auto blessTape = actorTapes.hasBuff(id, ACTOR_BUFF_BLESS);
    auto heroismTape = actorTapes.hasBuff(id, ACTOR_BUFF_HEROISM);
    auto stoneSkinTape = actorTapes.hasBuff(id, ACTOR_BUFF_STONESKIN);
    test.startTaping();
    game.tick(200); // The monster casts both spells.

    EXPECT_EQ(blessTape, tape(false, true));
    EXPECT_EQ(heroismTape, tape(false, true));
    EXPECT_EQ(stoneSkinTape, tape(false));
}

GAME_TEST(Issues, Issue774) {
    // Background actors in pain did idle motions. Armageddon threw them into the air, and they got up to fidget there.
    int titanId = prepareForBackgroundTitanTest(game, test);

    // Armageddon pushes sideways too, so the titan comes down on terrain of a different height than where it took off.
    auto flightTape = actorTapes.custom(titanId, [] (const Actor &actor) { return std::pair(actor.aiState, heightAboveFloor(actor)); });
    auto backgroundTape = actorTapes.custom(titanId, [] (const Actor &actor) { return !(actor.attributes & ACTOR_FULL_AI_STATE); });

    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(142); // Flies up and comes down.

    EXPECT_EQ(backgroundTape, tape(true)); // Never made it into full AI state.
    EXPECT_GT(flightTape.map([] (const auto &p) { return p.second; }).max(), 500); // Went flying...
    EXPECT_EQ(flightTape.back().second, 0); // ...landed...
    EXPECT_FALSE(flightTape.contains([] (const auto &p) { return p.second > 0 && p.first != Thrown; })); // ...and stayed thrown all the way up and down.
}

GAME_TEST(Issues, Issue779) {
    // Test that you can't load game from save menu
    test.playTraceFromTestData("issue_779.mm7", "issue_779.json");
    EXPECT_EQ(current_screen_type, SCREEN_SAVEGAME);
}

GAME_TEST(Issues, Issue783) {
    // Personality, Speed, Water Resistance and Water Breathing potions didn't wear off after a rest, all others did.
    auto timeTape = tapes.time();
    std::vector<std::pair<CharacterBuff, TestTape<bool>>> buffTapes;
    for (CharacterBuff buff : allPotionBuffs())
        buffTapes.emplace_back(buff, charTapes.hasBuff(0, buff));

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.tick();

    for (ItemId itemId : {ITEM_POTION_HASTE, ITEM_POTION_HEROISM, ITEM_POTION_BLESS, ITEM_POTION_PRESERVATION, ITEM_POTION_SHIELD,
                          ITEM_POTION_STONESKIN, ITEM_POTION_WATER_BREATHING, ITEM_POTION_MIGHT_BOOST, ITEM_POTION_INTELLECT_BOOST,
                          ITEM_POTION_PERSONALITY_BOOST, ITEM_POTION_ENDURANCE_BOOST, ITEM_POTION_SPEED_BOOST,
                          ITEM_POTION_ACCURACY_BOOST, ITEM_POTION_LUCK_BOOST, ITEM_POTION_FIRE_RESISTANCE,
                          ITEM_POTION_AIR_RESISTANCE, ITEM_POTION_WATER_RESISTANCE, ITEM_POTION_EARTH_RESISTANCE,
                          ITEM_POTION_MIND_RESISTANCE, ITEM_POTION_BODY_RESISTANCE}) {
        Item potion(itemId);
        potion.potionPower = 75; // Lasts for 37.5 hours.
        pParty->setHoldingItem(potion);
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drink the potion.
        game.tick(10); // Whoever hands over a potion recovers for 34 frames, so the four characters take turns.
    }

    // All buffs should expire way in the future.
    for (CharacterBuff buff : allPotionBuffs())
        EXPECT_GT(pParty->pCharacters[0].pCharacterBuffs[buff].GetExpireTime(), pParty->GetPlayingTime() + Duration::fromHours(10));

    game.restAndHeal();

    EXPECT_GT(timeTape.delta(), Duration::fromHours(8)); // Check that we did rest.
    EXPECT_LT(timeTape.delta(), Duration::fromHours(10)); // Check that we didn't wait out the buff expire times.
    for (const auto &[buff, buffTape] : buffTapes)
        EXPECT_EQ(buffTape, tape(false, true, false)) << "buff=" << static_cast<int>(buff); // Check that the buffs still expired.
}

GAME_TEST(Issues, Issue784) {
    // The Heroism potion gave Haste. Every potion should have its own effect and nothing else.
    std::vector<std::tuple<ItemId, CharacterBuff, std::vector<std::pair<Attribute, int>>, Duration>> testCases = {
        {ITEM_POTION_HASTE, CHARACTER_BUFF_HASTE, {}, 25_ticks}, // Attack recovery is 25 ticks shorter.
        {ITEM_POTION_HEROISM, CHARACTER_BUFF_HEROISM, {{ATTRIBUTE_MELEE_DMG_BONUS, 5}}, 0_ticks},
        {ITEM_POTION_BLESS, CHARACTER_BUFF_BLESS, {{ATTRIBUTE_ATTACK, 5}, {ATTRIBUTE_RANGED_ATTACK, 5}}, 0_ticks},
        {ITEM_POTION_PRESERVATION, CHARACTER_BUFF_PRESERVATION, {}, 0_ticks},
        {ITEM_POTION_SHIELD, CHARACTER_BUFF_SHIELD, {}, 0_ticks},
        {ITEM_POTION_STONESKIN, CHARACTER_BUFF_STONESKIN, {{ATTRIBUTE_AC_BONUS, 5}}, 0_ticks},
        {ITEM_POTION_WATER_BREATHING, CHARACTER_BUFF_WATER_WALK, {}, 0_ticks},
        {ITEM_POTION_MIGHT_BOOST, CHARACTER_BUFF_STRENGTH, {{ATTRIBUTE_MIGHT, 225}}, 0_ticks},
        {ITEM_POTION_INTELLECT_BOOST, CHARACTER_BUFF_INTELLIGENCE, {{ATTRIBUTE_INTELLIGENCE, 225}}, 0_ticks},
        {ITEM_POTION_PERSONALITY_BOOST, CHARACTER_BUFF_PERSONALITY, {{ATTRIBUTE_PERSONALITY, 225}}, 0_ticks},
        {ITEM_POTION_ENDURANCE_BOOST, CHARACTER_BUFF_ENDURANCE, {{ATTRIBUTE_ENDURANCE, 225}}, 0_ticks},
        {ITEM_POTION_SPEED_BOOST, CHARACTER_BUFF_SPEED, {{ATTRIBUTE_SPEED, 225}}, 16_ticks}, // More speed makes attack recovery shorter too.
        {ITEM_POTION_ACCURACY_BOOST, CHARACTER_BUFF_ACCURACY, {{ATTRIBUTE_ACCURACY, 225}}, 0_ticks},
        {ITEM_POTION_LUCK_BOOST, CHARACTER_BUFF_LUCK, {{ATTRIBUTE_LUCK, 225}}, 0_ticks},
        {ITEM_POTION_FIRE_RESISTANCE, CHARACTER_BUFF_RESIST_FIRE, {{ATTRIBUTE_RESIST_FIRE, 225}}, 0_ticks},
        {ITEM_POTION_AIR_RESISTANCE, CHARACTER_BUFF_RESIST_AIR, {{ATTRIBUTE_RESIST_AIR, 225}}, 0_ticks},
        {ITEM_POTION_WATER_RESISTANCE, CHARACTER_BUFF_RESIST_WATER, {{ATTRIBUTE_RESIST_WATER, 225}}, 0_ticks},
        {ITEM_POTION_EARTH_RESISTANCE, CHARACTER_BUFF_RESIST_EARTH, {{ATTRIBUTE_RESIST_EARTH, 225}}, 0_ticks},
        {ITEM_POTION_MIND_RESISTANCE, CHARACTER_BUFF_RESIST_MIND, {{ATTRIBUTE_RESIST_MIND, 225}}, 0_ticks},
        {ITEM_POTION_BODY_RESISTANCE, CHARACTER_BUFF_RESIST_BODY, {{ATTRIBUTE_RESIST_BODY, 225}}, 0_ticks}
    };

    for (const auto &[potionId, potionBuff, bonuses, speedup] : testCases) {
        SCOPED_TRACE(fmt::format("potion={}", std::to_underlying(potionId)));
        test.prepareForNextTest();
        auto buffsTape = tapes.custom([] {
            std::vector<CharacterBuff> result;
            for (CharacterBuff buff : pParty->pCharacters[0].pCharacterBuffs.indices())
                if (pParty->pCharacters[0].pCharacterBuffs[buff].Active())
                    result.push_back(buff);
            return result;
        });
        auto bonusesTape = tapes.custom([] {
            std::vector<std::pair<Attribute, int>> result;
            for (Attribute attribute : allAttributes())
                if (int bonus = pParty->pCharacters[0].GetMagicalBonus(attribute))
                    result.emplace_back(attribute, bonus);
            return result;
        });
        auto recoveryTape = tapes.custom([] { return pParty->pCharacters[0].GetAttackRecoveryTime(false); });
        game.startNewGame();
        test.startTaping();
        game.tick();
        Item potion(potionId);
        potion.potionPower = 75; // Boosts and resistances add three times this.
        pParty->setHoldingItem(potion);
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drink the potion.
        game.tick();
        EXPECT_EQ(buffsTape, tape({}, {potionBuff}));
        EXPECT_EQ(bonusesTape.back(), bonuses);
        EXPECT_EQ(recoveryTape.front() - recoveryTape.back(), speedup);
    }
}

GAME_TEST(Issues, Issue790) {
    // New Game in the game menu of a loaded game quit to the main menu instead of opening party creation.
    for (bool isLoadedGame : {false, true}) { // A new game and a loaded one run in separate branches of the main loop.
        SCOPED_TRACE(isLoadedGame ? "loaded game" : "new game");
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto statusTape = tapes.statusBar();
        game.startNewGame();
        if (isLoadedGame)
            game.loadGame(game.saveGame());
        test.startTaping();
        game.tick();

        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Open the game menu.
        game.tick();
        game.pressGuiButton("GameMenu_NewGame"); // Asks to click again.
        game.tick();
        game.pressGuiButton("GameMenu_NewGame"); // Confirm.
        game.tick(2); // The game menu closes, and party creation opens.

        EXPECT_CONTAINS(statusTape, "Are you sure?  Click again to start a New Game");
        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_MENU, SCREEN_PARTY_CREATION));
    }
}

GAME_TEST(Issues, Issue792) {
    // Loading a game from inside another game ran the old game's event timers against the loaded party.
    // The exploit: drink from an Erathia well for +20 Body Resistance and quicksave. Then start a new game and walk into
    // Erathia, where a first visit leaves the daily well reset pending. Quickloading let that pending reset clear the
    // loaded party's "drank today" bit, so the well paid out a second time, for +40.
    auto bonusTape = tapes.custom([] { return pParty->pCharacters[0].sResBodyBonus; });
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    game.teleportTo(MAP_ERATHIA, Vec3f(-12216, 1900, 961), 90); // Next to a well.
    game.tick(20); // Erathia's timers fire once on the first visit.
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Drink.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
    game.tick();

    game.startNewGame();
    game.teleportTo(MAP_ERATHIA, Vec3f(-12216, 1900, 961), 90); // Daily timers fire on a first visit, 30 game seconds in.
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload before they do.
    game.skipLoadingScreen();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Drink again, the well should refuse.
    game.tick();
    EXPECT_EQ(bonusTape, tape(0, 20, 0, 20)); // The new game has no bonus, the load brings back the first drink's +20.
    EXPECT_EQ(statusTape.count("+20 Body Resistance (Temporary)"), 1); // Only the first drink pays.
    EXPECT_CONTAINS(statusTape, "Refreshing!"); // The second one is refused.
}

GAME_TEST(Issues, Issue797) {
    // Jump spell not working - party should move and not take falling damage
    auto healthTape = tapes.totalHp();
    test.playTraceFromTestData("issue_797.mm7", "issue_797.json");
    EXPECT_EQ(healthTape.delta(), 0);
}

// 800

GAME_TEST(Issues, Issue808) {
    // Test that cycling characters with TAB do not assert when all characters are recovering
    test.playTraceFromTestData("issue_808.mm7", "issue_808.json"); // Should not assert
}

GAME_TEST(Issues, Issue814) {
    // Test that compare variable for autonotes do not assert
    test.playTraceFromTestData("issue_814.mm7", "issue_814.json"); // Should not assert
    EXPECT_EQ(pParty->pCharacters[0]._statBonuses[ATTRIBUTE_INTELLIGENCE], 25);
}

GAME_TEST(Issues, Issue815) {
    // The fountain outside the School of Sorcery in Bracada Desert gave its bonus once and never refilled.
    auto intellectTape = charTapes.custom([] (const Character &character) { return character._statBonuses[ATTRIBUTE_INTELLIGENCE]; });
    auto personalityTape = charTapes.custom([] (const Character &character) { return character._statBonuses[ATTRIBUTE_PERSONALITY]; });
    auto statusTape = tapes.statusBar();

    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_BRACADA_DESERT, Vec3f(1653, -16155, 1425), 180); // In front of the fountain.
    game.tick(20); // One game minute. Daily timers fire 30 game seconds into a first visit, which would refill the fountain after the first drink.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Drink.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Drink again on the same day.
    game.tick();
    game.pressGuiButton("Game_Rest"); // Opens the rest screen.
    game.tick();
    game.pressGuiButton("Rest_WaitTillDawn"); // Starts to wait.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Leaving the screen skips to dawn.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Drink on the next day. A daily timer has refilled the fountain.
    game.tick();

    EXPECT_EQ(statusTape.count("+25 Intellect and Personality (Temporary)"), 2); // The first drink of each day pays.
    EXPECT_CONTAINS(statusTape, "Refreshing!"); // The second drink on the first day is refused.
    EXPECT_EQ(intellectTape, tape({0, 0, 0, 0}, {25, 0, 0, 0}, {50, 0, 0, 0})); // Waiting until dawn doesn't take the bonus away, resting would.
    EXPECT_EQ(personalityTape, tape({0, 0, 0, 0}, {25, 0, 0, 0}, {50, 0, 0, 0}));
}

GAME_TEST(Issues, Issue816) {
    // The game asserted soon after the party entered the School of Sorcery. The school's script has two timers in a row,
    // so when the first one fired, the second one was the next instruction to run, which asserted.
    auto mapTape = tapes.map();
    auto membershipTape = tapes.questBit(QBIT_SORCERY_SCHOOL_MEMBERSHIP_BOUGHT);
    game.startNewGame();
    pParty->_questBits.set(QBIT_SORCERY_SCHOOL_MEMBERSHIP_BOUGHT); // One of the school's timers takes this away.
    game.teleportTo(MAP_BRACADA_DESERT, Vec3f(1570, -16472, 1377), 225); // In front of the School of Sorcery.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Asks whether to enter.
    game.tick();
    game.pressGuiButton("Transition_Yes"); // Enter the school.
    game.tick();
    game.skipLoadingScreen();
    game.tick(20); // One game minute. The school's timers fire 30 game seconds into a first visit.
    EXPECT_EQ(mapTape, tape(MAP_BRACADA_DESERT, MAP_SCHOOL_OF_SORCERY));
    EXPECT_EQ(membershipTape, tape(true, false)); // The timers have fired.
}

GAME_TEST(Issues, Issue820a) {
    // Cannot interact with fruit trees if party is too close.
    auto statusTape = tapes.statusBar();
    auto foodTape = tapes.food();
    test.playTraceFromTestData("issue_820A.mm7", "issue_820A.json");
    EXPECT_CONTAINS(statusTape, "Fruit Tree");
    EXPECT_GT(foodTape.back(), foodTape.front());
}

GAME_TEST(Issues, Issue820b) {
    // Cannot attack trees in Tularean forest.
    auto statusTape = tapes.statusBar();
    auto treeHealthTape = actorTapes.hp(80);
    test.playTraceFromTestData("issue_820B.mm7", "issue_820B.json");
    EXPECT_CONTAINS(statusTape, fmt::format("Zoltan hits Tree for {} damage", -treeHealthTape.delta()));
    EXPECT_LT(treeHealthTape.delta(), 0);
}

GAME_TEST(Issues, Issue830) {
    // Mouseover hints for UI elements not showing
    game.startNewGame();
    game.tick(1);
    engine->_statusBar->clearEvent();
    // Portrait: Name and conditions of the character
    game.moveMouse(65, 424);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Zoltan the Knight: Good");
    //HP / SP Bar(either one) : Display current and max HP and SP both
    game.moveMouse(102, 426);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "45 / 45 Hit Points    0 / 0 Spell Points");
    // Minimap : Display time, day of the week and full date
    game.moveMouse(517, 111);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "9:00am Monday 1 January 1168");
    //Zoom in / out minimap buttons : Display description of the button
    game.moveMouse(523, 140);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Zoom In");
    game.moveMouse(577, 140);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Zoom Out");
    // Food : Display total amount of food(bit redundant, but it is there)
    game.moveMouse(520, 329);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "You have 7 food");
    // Gold : Display amount of gold on party and in bank
    game.moveMouse(575, 327);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "You have 200 total gold, 0 in the Bank");
    // Books : Description of each book(journal, autonotes etc)
    game.moveMouse(513, 387);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Current Quests");
    game.moveMouse(540, 382);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Auto Notes");
    game.moveMouse(556, 381);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Maps");
    game.moveMouse(586, 396);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Calendar");
    game.moveMouse(611, 400);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "History");
    // Buttons : Description of the 4 buttons in the corner(cast spell, rest, quick ref, game options)
    game.moveMouse(494, 461);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Cast Spell");
    game.moveMouse(541, 460);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Rest");
    game.moveMouse(585, 461);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Quick Reference");
    game.moveMouse(621, 460);
    game.tick(1);
    EXPECT_EQ(engine->_statusBar->get(), "Game Options");
}

GAME_TEST(Issues, Issue832) {
    // Death Blossom + ice blast crash.
    auto spritesTape = tapes.sprites();
    auto deathsTape = actorTapes.countByState(AIState::Dead);
    test.playTraceFromTestData("issue_832.mm7", "issue_832.json");

    // Check that there was a frame with both ice blast and death blossom sprites in the air. The crash was due to
    // spell targeting code stumbling when encountering non-monster sprites in the sprite list.
    EXPECT_TRUE(spritesTape.contains([] (const AccessibleVector<SpriteId> &sprites) {
        return sprites.containsAll(SPRITE_SPELL_EARTH_DEATH_BLOSSOM_FALLOUT, SPRITE_SPELL_WATER_ICE_BLAST);
    }));

    // Peasants were harmed during recording of this trace.
    EXPECT_EQ(deathsTape.frontBack(), tape(0, 2));
}

GAME_TEST(Issues, Issue833a) {
    // Test that quick spell is castable on Shift+click.
    auto manaTape = charTapes.mp(0);
    auto quickSpellTape = charTapes.quickSpell(0);
    auto spritesTape = tapes.sprites();
    test.playTraceFromTestData("issue_833a.mm7", "issue_833a.json");
    EXPECT_EQ(manaTape.delta(), -2);
    EXPECT_EQ(quickSpellTape, tape(SPELL_FIRE_FIRE_BOLT));
    EXPECT_CONTAINS(spritesTape.flatten(), SPRITE_SPELL_FIRE_FIRE_BOLT_IMPACT); // Fire bolt was cast by 1st character.
}

GAME_TEST(Issues, Issue833b) {
    // Shift+clicking a monster with no quick spell set asserted. The click should attack.
    auto manaTape = charTapes.mp(0);
    auto quickSpellTape = charTapes.quickSpell(0);
    auto actorsHpTape = actorTapes.totalHp();
    auto soundsTape = tapes.sounds();
    test.playTraceFromTestData("issue_833b.mm7", "issue_833b.json");
    EXPECT_EQ(manaTape.delta(), 0);
    EXPECT_EQ(quickSpellTape, tape(SPELL_NONE));
    EXPECT_EQ(actorsHpTape.size(), 1); // No one was hurt.
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_swing_with_blunt_weapon01);
    EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
}

GAME_TEST(Issues, Issue840) {
    // Leaving the spell list in the Erathia body guild crashed when the guild's movie wasn't there.
    auto houseTape = tapes.house();
    auto dialogueTape = tapes.dialogueType();
    auto movieTape = tapes.custom([] { return !!pMovie_Track; });
    game.startNewGame();
    pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_BODY_GUILD] = true;
    game.teleportTo(MAP_ERATHIA, Vec3f(-528, 5710, 1440), 90); // In front of the guild's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    test.startTaping();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Spells.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_BODY_GUILD_ERATHIA));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_GUILD_BUY_BOOKS, DIALOGUE_MAIN));
    EXPECT_EQ(movieTape, tape(false)); // Game tests run with no_video on.
}

GAME_TEST(Issues, Issue844) {
    // Test that entering trainer in Stone City does not assert
    auto screenTape = tapes.screen();
    test.playTraceFromTestData("issue_844.mm7", "issue_844.json"); // Should not assert
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE));
}

GAME_TEST(Issues, Issue867) {
    // Test that temple donations work correctly
    test.playTraceFromTestData("issue_867.mm7", "issue_867.json");
    EXPECT_TRUE(pParty->pPartyBuffs[PARTY_BUFF_WIZARD_EYE].Active());
}

GAME_TEST(Issues, Issue868) {
    // Test that resurrecting in evil temples set zombie status.
    auto conditionTape = tapes.custom([] { return pParty->pCharacters[0].GetMajorConditionIdx(); });
    test.playTraceFromTestData("issue_868.mm7", "issue_868.json");
    EXPECT_EQ(conditionTape, tape(CONDITION_DEAD, CONDITION_ZOMBIE));
}

GAME_TEST(Issues, Issue872) {
    // Test that loading game set correct names on unique NPCs.
    test.playTraceFromTestData("issue_872.mm7", "issue_872.json");
    FlatHirelings buf;
    buf.Prepare();
    EXPECT_NE(buf.Get(0)->name, "Dummy");
}

GAME_TEST(Issues, Issue878) {
    // The amount to deposit in a bank couldn't be typed on the numpad.
    auto houseTape = tapes.house();
    auto bankTape = tapes.custom([] { return pParty->uNumGoldInBank; });
    auto goldTape = tapes.gold();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_ERATHIA, Vec3f(-9578, 10528, 256), 0); // In front of the door of the Bank of Erathia.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Deposit.
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_NUMPAD_1, PlatformKey::KEY_NUMPAD_2, PlatformKey::KEY_NUMPAD_3})
        game.pressAndReleaseKey(key, MOD_NUM);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_BANK_ERATHIA));
    EXPECT_EQ(bankTape, tape(0, 123));
    EXPECT_EQ(goldTape, tape(200, 77));
}

GAME_TEST(Issues, Issue880) {
    // Arcomage deck missing from white cliff caves
    auto objectsTape = tapes.custom( [] { return std::ranges::count_if(pSpriteObjects, [](const SpriteObject& obj) {return obj.uObjectDescID != 0; }); });
    test.playTraceFromTestData("issue_880.mm7", "issue_880.json");
    EXPECT_EQ(objectsTape.front(), objectsTape.back());
    EXPECT_EQ(pSpriteObjects[0].containing_item.itemId, ITEM_QUEST_ARCOMAGE_DECK);
}

GAME_TEST(Issues, Issue895) {
    // Test that entering magic guild does not shift date
    auto timeTape = tapes.time();
    test.playTraceFromTestData("issue_895.mm7", "issue_895.json");
    EXPECT_LT(timeTape.delta(), Duration::fromMinutes(5));
}

// 900

GAME_TEST(Issues, Issue906) {
    // Monsters never cast Bless or Heroism. They should cast them, and cast them again when they have run out.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    Vec3f startPos = pParty->pos;
    int id = game.spawnMonster(startPos + Vec3f(0, 1000, 0), MONSTER_FIGHTER_PLATE_A, SPAWN_STATIONARY)->id; // Casts Bless and Heroism.
    auto blessTape = actorTapes.hasBuff(id, ACTOR_BUFF_BLESS);
    auto heroismTape = actorTapes.hasBuff(id, ACTOR_BUFF_HEROISM);
    test.startTaping();
    game.tick(200); // The monster casts both spells.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(12600, 20224, 0), 0); // Far from the monster, because the party can't wait with an enemy nearby.
    game.pressAndReleaseKey(PlatformKey::KEY_R); // Opens the rest menu.
    game.tick();
    for (int i = 0; i < 2; i++) { // Both spells last about 80 minutes.
        game.pressGuiButton("Rest_Wait1Hour");
        game.tick(2); // An hour of waiting takes two frames.
    }
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes it.
    game.tick();
    game.teleportTo(MAP_EMERALD_ISLAND, startPos, 90); // Back to the monster.
    game.tick(200); // It casts both spells again.

    EXPECT_EQ(blessTape, tape(false, true, false, true));
    EXPECT_EQ(heroismTape, tape(false, true, false, true));
}

GAME_TEST(Issues, Issue920a) {
    // Background actors stayed in pain after armageddon. The AI loop skipped actors in pain so they wouldn't get up in
    // mid-air, and as a result they didn't get up until the party came close.
    int titanId = prepareForBackgroundTitanTest(game, test);

    auto flightTape = actorTapes.custom(titanId, [] (const Actor &actor) { return std::pair(actor.aiState, heightAboveFloor(actor)); });
    auto backgroundTape = actorTapes.custom(titanId, [] (const Actor &actor) { return !(actor.attributes & ACTOR_FULL_AI_STATE); });

    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(142); // Flies up, comes down and gets up.

    EXPECT_EQ(backgroundTape, tape(true)); // Never made it into full AI state.
    EXPECT_TRUE(flightTape.contains([] (const auto &p) { return p.first == Thrown; })); // Got thrown...
    EXPECT_GT(flightTape.map([] (const auto &p) { return p.second; }).max(), 500); // ...went flying...
    EXPECT_EQ(flightTape.back().second, 0); // ...landed...
    EXPECT_EQ(flightTape.back().first, Standing); // ...and got up.
}

GAME_TEST(Issues, Issue920b) {
    // Background actors stayed in pain after a hit. The AI loop skipped actors in pain so that they wouldn't get up in
    // mid-air, and a hit left them in pain until the party came close. A hit should hold a monster in pain for the
    // length of its pain animation, with nothing else meanwhile, and it should get up right after.
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    // Only the nearest actors get full AI, and party attacks on far away background actors do nothing. With a crowd of
    // peasants nearer to the party, a titan within reach is a background actor.
    for (int i = 0; i < engine->config->gameplay.MaxActiveAIActors.value(); i++)
        game.spawnMonster(pParty->pos + Vec3f(0, -800, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_FRIENDLY | SPAWN_STATIONARY);
    int titanId = game.spawnMonster(pParty->pos + Vec3f(0, 2000, 0), MONSTER_TITAN_A, SPAWN_DUMMY)->id;

    auto hpTape = actorTapes.hp(titanId);
    auto stateTape = actorTapes.aiState(titanId);
    auto backgroundTape = actorTapes.custom(titanId, [] (const Actor &actor) { return !(actor.attributes & ACTOR_FULL_AI_STATE); });
    auto actionTape = actorTapes.custom(titanId, [] (const Actor &actor) { return std::tuple(actor.aiState, actor.currentActionTime, actor.currentActionLength); });
    game.pointMouseAtActor(titanId);
    game.castQuickSpell(0, SPELL_WATER_ICE_BOLT);
    game.tick(12); // The bolt flies over, the titan flinches and gets up.

    EXPECT_EQ(backgroundTape, tape(true)); // Never made it into full AI state.
    EXPECT_LT(hpTape.delta(), 0); // The bolt hit.
    ASSERT_EQ(stateTape.count(InPain), 1); // In pain once, with nothing in between...
    EXPECT_NE(stateTape.back(), InPain); // ...and up again afterwards.
    auto inPain = actionTape.filter([] (const auto &p) { return std::get<0>(p) == InPain; });
    auto [_, lastTime, painLength] = inPain.back();
    EXPECT_EQ(std::get<1>(inPain.front()), 0_ticks); // The pain started with the hit...
    EXPECT_LT(lastTime, painLength); // ...held while the pain animation ran...
    EXPECT_GE(lastTime + Duration::fromRealtimeMilliseconds(100), painLength); // ...and ended on the frame it ran out.
}

GAME_TEST(Issues, Issue920c) {
    // A monster that armageddon throws onto a hillside should get up there. It comes to rest a few units above the
    // floor point under its center, where its collision sphere touches the slope.
    prepareForArmageddonTest(game, test);
    int titanId = game.spawnMonster(Vec3f(11078, 4598, 495), MONSTER_TITAN_A, SPAWN_DUMMY)->id; // On the hillside past the bridge.

    auto flightTape = actorTapes.custom(titanId, [] (const Actor &actor) { return std::pair(actor.aiState, heightAboveFloor(actor)); });

    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(171); // Flies up and comes down on the hillside.

    EXPECT_GT(flightTape.front().second, 1); // Stood on the slope, above the floor point under it...
    EXPECT_GT(flightTape.map([] (const auto &p) { return p.second; }).max(), 500); // ...went flying...
    EXPECT_GT(flightTape.back().second, 1); // ...came down on the slope again...
    EXPECT_LT(flightTape.back().second, 10); // ...rather than in mid-air...
    EXPECT_EQ(flightTape.back().first, Standing); // ...and got up.
}

GAME_TEST(Issues, Issue920d) {
    // A thrown monster shouldn't get up in mid-air when it bumps into a hovering one on its way down from armageddon.
    prepareForArmageddonTest(game, test);
    for (int i = 0; i < 30; i++) { // As many hovering monsters as get full AI, nothing bumps into the others.
        Vec3f pos = pParty->pos + Vec3f(i % 6 * 120 - 300, 1200 + i / 6 * 120, 0);
        for (int j = 0; j < 3; j++)
            game.spawnMonster(pos, MONSTER_TITAN_A, SPAWN_DUMMY);
        game.spawnMonster(pos + Vec3f(0, 0, 150 + 20 * i), MONSTER_BEHOLDER_A, SPAWN_DUMMY);
    }

    auto thrownTape = actorTapes.countByState(Thrown);
    auto upInMidairTape = tapes.custom([] {
        return std::ranges::count_if(pActors, [] (const Actor &actor) {
            return !actor.monsterInfo.flying && actor.aiState != Thrown && heightAboveFloor(actor) > 10; // Titans still shuffle about on the ground.
        });
    });
    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(68); // Armageddon's push ends, and the slowest titans fall into the hovering monsters.

    EXPECT_EQ(thrownTape.max(), 90); // Armageddon threw all the titans...
    EXPECT_EQ(upInMidairTape, tape(0)); // ...and none got up in the air.
}

GAME_TEST(Issues, Issue929) {
    // Pointing at a blaster in a weapon shop's sell mode asserted.
    auto houseTape = tapes.house();
    auto dialogueTape = tapes.dialogueType();
    auto goldTape = tapes.gold();
    auto itemsTape = tapes.totalItemCount();
    auto textsTape = tapes.allGUIWindowsText();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_BLASTER));
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the door of The Knight's Blade.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Sell.
    game.tick();
    game.moveMouse(30, 33); // The middle of the blaster's first cell. The grid starts at (14, 17).
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_WEAPON_SHOP_EMERALD_ISLAND));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_SHOP_DISPLAY_EQUIPMENT, DIALOGUE_SHOP_SELL));
    EXPECT_CONTAINS(textsTape.flatten(), "Hmph.  Looks like junk to me. <yawn> I suppose I could give you oh, say, 1 gold pieces for it.");
    EXPECT_EQ(goldTape.delta(), +1); // A blaster's value is 0, and a sale pays at least 1 gold.
    EXPECT_EQ(itemsTape.delta(), -1);
}

GAME_TEST(Issues, Issue939) {
    // The quick reference's Shoot ignored the bow skill and its Skills count included the hidden skills.
    auto shootTape = tapes.custom([] { return pParty->pCharacters[0].GetRangedAttack(); });
    auto skillsTape = tapes.custom([] { return pParty->pCharacters[0].visibleSkillCount(); });
    game.startNewGame();
    Character &character = pParty->pCharacters[0];
    character.inventory.equip(ITEM_SLOT_BOW, Item(ITEM_CROSSBOW));
    character.setSkillValue(SKILL_BOW, CombinedSkillValue::none());
    character.setSkillValue(SKILL_CLUB, CombinedSkillValue::none());
    character.setSkillValue(SKILL_MISC, CombinedSkillValue::none());
    test.startTaping();
    game.tick();
    character.setSkillValue(SKILL_BOW, CombinedSkillValue::novice(5));
    game.tick();
    character.setSkillValue(SKILL_CLUB, CombinedSkillValue::novice()); // Club and Misc are hidden skills.
    character.setSkillValue(SKILL_MISC, CombinedSkillValue::novice());
    game.tick();
    EXPECT_EQ(shootTape.delta(), 5); // Bow skill adds one point of Shoot per level, at every mastery.
    EXPECT_EQ(skillsTape.delta(), 1); // Only Bow counts, Club and Misc are hidden.
}

GAME_TEST(Issues, Issue959) {
    // Human town halls played no greeting.
    auto houseTape = tapes.house();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90); // In front of the town hall door.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    EXPECT_EQ(houseTape.back(), HOUSE_TOWN_HALL_HARMONDALE);
    EXPECT_EQ(soundsTape.flatten().count(SOUND_HumanTownHall), 1);
}

GAME_TEST(Issues, Issue970) {
    // Armor class went up with accuracy and not with speed.
    for (auto [potion, attribute, acChange] : {std::tuple(ITEM_POTION_SPEED_BOOST, ATTRIBUTE_SPEED, +8),
                                               std::tuple(ITEM_POTION_ACCURACY_BOOST, ATTRIBUTE_ACCURACY, 0)}) {
        test.prepareForNextTest();
        auto attributeTape = charTapes.stat(0, attribute);
        auto acTape = charTapes.ac(0);
        auto baseAcTape = charTapes.custom(0, [] (const Character &character) { return character.GetBaseAC(); });
        game.startNewGame();
        test.startTaping();
        game.tick();
        Item item(potion);
        item.potionPower = 10;
        pParty->setHoldingItem(item);
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drink the potion.
        game.tick();
        EXPECT_EQ(attributeTape.delta(), +30); // Three points per point of the potion's power.
        EXPECT_EQ(acTape.delta(), acChange);
        EXPECT_EQ(baseAcTape.delta(), acChange);
    }
}

GAME_TEST(Issues, Issue987) {
    // Light and Dark grandmaster teachers should accept either corresponding final promotion.

    auto expectGrandmasterTrainingAvailable = [](Class classType, Skill skill) {
        Character& character = pParty->activeCharacter();
        character.classType = classType;
        character.setSkillValue(skill, CombinedSkillValue(10, MASTERY_MASTER));
        pParty->SetGold(100000);

        NPCData teacher;
        teacher.dialogue_1_evt_id = 200 + 3 * std::to_underlying(skill) + 2;
        ASSERT_EQ(handleScriptedNPCTopicSelection(DIALOGUE_SCRIPTED_LINE_1, &teacher), DIALOGUE_MASTERY_TEACHER_OFFER);

        npcDialogueOptionString(DIALOGUE_MASTERY_TEACHER_LEARN, &teacher);
        selectSpecialNPCTopicSelection(DIALOGUE_MASTERY_TEACHER_LEARN, &teacher);

        EXPECT_EQ(character.getSkillValue(skill).mastery(), MASTERY_GRANDMASTER);
    };

    game.startNewGame();
    game.tick(2);
    expectGrandmasterTrainingAvailable(CLASS_ARCHAMGE, SKILL_LIGHT);
    expectGrandmasterTrainingAvailable(CLASS_PRIEST_OF_SUN, SKILL_LIGHT);
    expectGrandmasterTrainingAvailable(CLASS_LICH, SKILL_DARK);
    expectGrandmasterTrainingAvailable(CLASS_PRIEST_OF_MOON, SKILL_DARK);
}

GAME_TEST(Issues, Issue996) {
    // Attack damage of a blaster and an offhand weapon counted only the blaster.
    auto attackTape = tapes.custom([] { return pParty->pCharacters[0].GetActualAttack(false); });
    auto attackDamageTape = tapes.custom([] { return pParty->pCharacters[0].GetMeleeDamageString(); });
    auto shootTape = tapes.custom([] { return pParty->pCharacters[0].GetRangedAttack(); });
    auto shootDamageTape = tapes.custom([] { return pParty->pCharacters[0].GetRangedDamageString(); });
    game.startNewGame();
    Character &character = pParty->pCharacters[0];
    character.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BLASTER_RIFLE));
    character.inventory.equip(ITEM_SLOT_OFF_HAND, Item(ITEM_SPECIAL_VILLAINS_BLADE));
    test.startTaping();
    game.tick();
    // TODO(captainurist): a second weapon raises the attack of both. Look into counting each weapon separately.
    EXPECT_EQ(attackTape, tape(25)); // 12 from each weapon and 1 from the sword skill.
    EXPECT_EQ(attackDamageTape, tape("32 - 61"));
    EXPECT_EQ(shootTape, tape(13)); // TODO(captainurist): should be 12, the sword skill shouldn't count for shooting.
    EXPECT_EQ(shootDamageTape, tape("17 - 37"));
}
