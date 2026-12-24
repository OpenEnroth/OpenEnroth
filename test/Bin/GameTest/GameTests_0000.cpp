#include <unordered_set>
#include <string>
#include <string_view>
#include <algorithm>
#include <utility>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Arcomage/Arcomage.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/GUIProgressBar.h"

#include "Engine/Tables/ItemTable.h"
#include "Engine/SaveLoad.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Party.h"
#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Spells/CastSpellInfo.h"

#include "Media/MediaPlayer.h"

#include "Library/Platform/Interface/PlatformEnumFunctions.h"

#include "Utility/ScopeGuard.h"

#include "GameTestCommon.h"


// 100

GAME_TEST(Issues, Issue123) {
    // Party fell out of flight below grandmaster on the 5-minute regeneration tick. The curse check there compared the
    // caster's curse time to the spell's power, and that time is zero for a caster who isn't cursed.
    auto zTape = tapes.custom([] { return pParty->pos.z; });
    auto flyingTape = tapes.custom([] { return pParty->bFlying; });
    auto mpTape = charTapes.mp(3);
    game.startNewGame();
    pParty->pCharacters[3].setSkillValue(SKILL_AIR, CombinedSkillValue(4, MASTERY_EXPERT));
    pParty->pCharacters[3].bHaveSpell[SPELL_AIR_FLY] = true;
    game.castSpell(3, SPELL_AIR_FLY);
    game.pressKey(PlatformKey::KEY_PAGEUP);
    game.tick(3);
    game.releaseKey(PlatformKey::KEY_PAGEUP);
    test.startTaping();
    game.tick(150); // Crosses one 5-minute regeneration tick, where Fly below grandmaster drains mana, with time left to fall.
    EXPECT_EQ(flyingTape, tape(true));
    EXPECT_LT(zTape.max() - zTape.min(), 10); // Flight bobs up and down a little.
    EXPECT_EQ(mpTape.delta(), -1);
}

GAME_TEST(Issues, Issue125) {
    // The party wasn't hurt by its own fireballs exploding at close range.
    auto hpsTape = charTapes.hps();
    auto spritesTape = tapes.sprites();
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    int goblinId = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY)->id;
    auto goblinHpTape = actorTapes.hp(goblinId);
    test.startTaping();
    game.castQuickSpellAtActor(3, SPELL_FIRE_FIREBALL, goblinId);
    game.tick(5); // The fireball flies to the goblin and explodes.
    EXPECT_CONTAINS(spritesTape.flatten(), SPRITE_SPELL_FIRE_FIREBALL_IMPACT);
    EXPECT_LT(goblinHpTape.delta(), 0);
    for (int i = 0; i < 4; i++)
        EXPECT_LT(hpsTape.slice(i).delta(), 0);
}

GAME_TEST(Issues, Issue159) {
    // Saving a game with a Lloyd's Beacon loaded from a save threw an exception.
    auto beaconImageWidthTape = charTapes.custom(3, [] (const Character &character) {
        const auto &beacon = character.vBeacons[0];
        return beacon && beacon->image ? beacon->image->width() : 0;
    });
    auto saveCountTape = tapes.custom([] { return ufs->ls("saves").size(); });
    game.startNewGame();
    test.startTaping();

    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT);
    game.tick(3);
    game.pressGuiButton("LloydsBook_Slot0");
    game.tick(2); // The book closes.
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave the new beacon.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload, the beacon now comes from the save.
    game.skipLoadingScreen();
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave the loaded beacon.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload, the picture now comes from the second quicksave.
    game.skipLoadingScreen();

    EXPECT_EQ(saveCountTape, tape(1, 2, 3)); // The autosave, then two quicksaves.
    EXPECT_EQ(beaconImageWidthTape, tape(0, 92)); // Lloyd's Beacon pictures are 92 pixels wide.
}

GAME_TEST(Issues, Issue163) {
    // Testing that pressing the Load Game button doesn't crash even if the 'saves' folder doesn't exist.
    ufs->remove("saves");
    EXPECT_FALSE(ufs->exists("saves"));

    game.pressGuiButton("MainMenu_LoadGame"); // Shouldn't crash.
    game.tick(10);
    EXPECT_TRUE(saveLoadMenu()->slots().empty()); // No saves listed.

    game.pressGuiButton("LoadMenu_Load");
    game.tick(10);
    EXPECT_EQ(currentScreenType(), SCREEN_LOADGAME);
    EXPECT_FALSE(pGameLoadingUI_ProgressBar->IsActive()); // Load button shouldn't do anything.
}

GAME_TEST(Issues, Issue198) {
    // Check that items can't end up out of bounds of character's inventory.
    test.playTraceFromTestData("issue_198.mm7", "issue_198.json");

    for (const Character &character : pParty->pCharacters) {
        for (InventoryConstEntry entry : character.inventory.entries()) {
            Recti geometry = entry.geometry();

            EXPECT_LE(geometry.x + geometry.w, character.inventory.gridSize().w);
            EXPECT_LE(geometry.y + geometry.h, character.inventory.gridSize().h);
        }
    }
}

// 200

GAME_TEST(Issues, Issue201) {
    // Unhandled EVENT_ShowMovie in Event Processor
    auto healthTape = tapes.totalHp();
    auto mapTape = tapes.map();
    auto daysTape = tapes.custom([] { return pParty->GetPlayingTime().toDays(); });
    auto screenTape = tapes.screen();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(false);
    pParty->_questBits.set(QBIT_EMERALD_ISLAND_SCAVENGER_HUNT_WON); // Lord Markham hands the ship to the winners.
    pParty->pCharacters[0].health = 1;
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(16154, 8560, 128), 180); // In front of Markham's Headquarters.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc0"); // Lord Markham.
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Congratulations.
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Your ship.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(11008, 34, 193), 90); // In front of the Lady Margaret.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Cast off!
    game.tick(); // The sailing movie starts.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Skips the movie.
    game.tick(2); // The party arrives in Harmondale.
    EXPECT_GT(healthTape.delta(), 0); // Party should heal.
    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_HARMONDALE)); // Emerald isle to Harmondale.
    EXPECT_EQ(daysTape.delta(), 7); // Time should advance by a week.
    EXPECT_CONTAINS(screenTape, SCREEN_VIDEO); // The sailing movie should play.
}

GAME_TEST(Issues, Issue202) {
    // Judge doesn't move to house and stays with the party.
    auto hirelingsTape = tapes.custom([] { return pParty->CountHirelings(); });
    auto alignmentTape = tapes.custom([] { return pParty->alignment; });
    test.playTraceFromTestData("issue_202.mm7", "issue_202.json");
    EXPECT_EQ(hirelingsTape.delta(), -1); // Judge shouldn't be with party anymore.
    EXPECT_EQ(alignmentTape, tape(PartyAlignment_Neutral, PartyAlignment_Evil)); // Party should turn evil.
}

GAME_TEST(Issues, Issue203) {
    // Judge's "I lost it" shouldn't crash.
    test.playTraceFromTestData("issue_203.mm7", "issue_203.json");
}

GAME_TEST(Issues, Issue211) {
    // Crash during accidental ok double click
    test.playTraceFromTestData("issue_211.mm7", "issue_211.json");
}

GAME_TEST(Issues, Issue223) {
    // Fire and air resistances weren't reset in a new game.
    auto fireTape = charTapes.resistances(ATTRIBUTE_RESIST_FIRE);
    auto airTape = charTapes.resistances(ATTRIBUTE_RESIST_AIR);
    game.startNewGame();
    for (Character &character : pParty->pCharacters) {
        character.sResFireBase = character.sResAirBase = 10;
        character.sResFireBonus = character.sResAirBonus = 20;
    }
    test.startTaping();
    game.startNewGame();
    // expect normal resistances after restart 55-00-00-00.
    EXPECT_EQ(fireTape, tape({35, 30, 30, 30}, {5, 0, 0, 0}));
    EXPECT_EQ(airTape, tape({35, 30, 30, 30}, {5, 0, 0, 0}));
}

GAME_TEST(Issues, Issue238) {
    // Party vertical flight speed doesnt use frame pacing
    test.playTraceFromTestData("issue_238.mm7", "issue_238.json");
    EXPECT_LT(pParty->pos.z, 2500);
}

GAME_TEST(Issues, Issue248) {
    // Crash in NPC dialog.
    auto screenTape = tapes.screen();
    test.playTraceFromTestData("issue_248.mm7", "issue_248.json");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_NPC_DIALOGUE, SCREEN_GAME));
}

GAME_TEST(Issues, Issue268) {
    // Crash in ODM_GetFloorLevel.
    test.playTraceFromTestData("issue_268.mm7", "issue_268.json");
}

GAME_TEST(Issues, Issue271) {
    // Party shouldn't yell when landing from flight.
    auto expressionTape = charTapes.portrait(1);
    auto landingTape = tapes.custom([] { return !!(pParty->uFlags & PARTY_FLAG_LANDING); });
    auto zTape = tapes.custom([] { return pParty->pos.z; });
    test.playTraceFromTestData("issue_271.mm7", "issue_271.json");
    EXPECT_MISSES(expressionTape, PORTRAIT_FEAR);
    EXPECT_EQ(landingTape, tape(false, true));
    EXPECT_LT(zTape.delta(), -1000);
}

GAME_TEST(Issues, Issue272a) {
    // The Default button in the key bindings menu brought back the keys the menu was opened with, not the default ones.
    auto rightTape = tapes.config(engine->config->keybindings.Right);
    auto openKeyBindings = [&] {
        game.pressGuiButton("GameMenu_Controls");
        game.tick(2);
        game.pressGuiButton("GameOptions_KeyBindings");
        game.tick(2);
    };
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    openKeyBindings();
    game.pressGuiButton("KeyBinding_Key3"); // Turning right.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_H);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Leaving for the game menu saves the new key.
    game.tick(2);
    openKeyBindings();
    game.pressGuiButton("KeyBinding_Default");
    game.tick(2);
    EXPECT_EQ(rightTape, tape(PlatformKey::KEY_RIGHT, PlatformKey::KEY_H, PlatformKey::KEY_RIGHT)); // Pressing 'default' resets keys.
}

GAME_TEST(Issues, Issue272b) {
    // Check you cant leave menu with conflicting keys.
    test.playTraceFromTestData("issue_272b.mm7", "issue_272b.json");
    EXPECT_EQ(currentScreenType(), SCREEN_KEYBOARD_OPTIONS);
    EXPECT_EQ(engine->_statusBar->get(), "Please resolve all key conflicts!");
}

GAME_TEST(Issues, Issue289a) {
    // Collisions climbing walls in dragon cave.
    auto zTape = tapes.custom([] { return pParty->pos.z; });
    test.playTraceFromTestData("issue_289a.mm7", "issue_289a.json");
    // Shouldnt climb too high
    EXPECT_LT(zTape.max(), 350);
}

GAME_TEST(Issues, Issue289b) {
    // Collisions clipping through surfaces.
    float rx = 12032.0f, ry = 3720.0f;
    float rr = 12224.0f, rt = 3912.0f;
    auto distTape = tapes.custom([&] {
        // test party distance to square of pillar
        float dx = std::max({ rx - pParty->pos.x, 0.0f, pParty->pos.x - rr });
        float dy = std::max({ ry - pParty->pos.y, 0.0f, pParty->pos.y - rt });
        return (dx*dx + dy*dy);
    });
    test.playTraceFromTestData("issue_289b.mm7", "issue_289b.json");
    EXPECT_GT(distTape.min(), pParty->radius * pParty->radius);
}

GAME_TEST(Issues, Issue290) {
    // Town Hall bugs.
    auto fineTape = tapes.custom([] { return pParty->GetFine(); });
    auto goldTape = tapes.gold();
    test.playTraceFromTestData("issue_290.mm7", "issue_290.json");
    EXPECT_EQ(fineTape.delta(), -1000);
    EXPECT_EQ(goldTape.delta(), -1000);
}

GAME_TEST(Issues, Issue292a) {
    // Collisions - slip through signs
    auto yTape = tapes.custom([] { return pParty->pos.y; });
    test.playTraceFromTestData("issue_292a.mm7", "issue_292a.json");
    // Shouldnt pass through sign
    EXPECT_LT(yTape.max(), 4855.0f);
}

GAME_TEST(Issues, Issue292b) {
    // Collisions - becoming stuck
    float rx = -3028.0f, ry = 5815.0f;
    float rr = -2894.0f, rt = 6090.0f;
    auto distTape = tapes.custom([&] {
        // test party distance to square of altar
        float dx = std::max({ rx - pParty->pos.x, 0.0f, pParty->pos.x - rr });
        float dy = std::max({ ry - pParty->pos.y, 0.0f, pParty->pos.y - rt });
        return (dx * dx + dy * dy);
        });
    test.playTraceFromTestData("issue_292b.mm7", "issue_292b.json");
    EXPECT_GT(distTape.min(), pParty->radius * pParty->radius);
}

GAME_TEST(Issues, Issue293a) {
    // Test that barrels in castle Harmondale work and can be triggered only once, and that trash piles work,
    // give an item once, but give disease indefinitely.
    auto totalItemsTape = tapes.totalItemCount();
    auto conditionsTape = charTapes.conditions();
    test.playTraceFromTestData("issue_293a.mm7", "issue_293a.json", [] {
        EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_MIGHT], 30);
        EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_INTELLIGENCE], 5);
        EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_PERSONALITY], 5);
        EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_ENDURANCE], 13);
        EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_SPEED], 14);
        EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_ACCURACY], 13);
        EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_LUCK], 7);
    });

    EXPECT_EQ(totalItemsTape.delta(), +1);
    EXPECT_EQ(conditionsTape.frontBack(), tape({CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD, CONDITION_GOOD},
                                               {CONDITION_DISEASE_WEAK, CONDITION_DISEASE_WEAK, CONDITION_DISEASE_WEAK, CONDITION_DISEASE_WEAK}));
    EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_MIGHT], 30);
    EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_INTELLIGENCE], 7); // +2
    EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_PERSONALITY], 5);
    EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_ENDURANCE], 13);
    EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_SPEED], 14);
    EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_ACCURACY], 15); // +2
    EXPECT_EQ(pParty->pCharacters[0]._stats[ATTRIBUTE_LUCK], 7);
}

GAME_TEST(Issues, Issue293b) {
    // Test that table food in castle Harmondale is pickable only once and gives apples.
    auto foodTape = tapes.food();
    auto totalItemsTape = tapes.totalItemCount();
    auto hasAppleTape = tapes.hasItem(ITEM_RED_APPLE);
    test.playTraceFromTestData("issue_293b.mm7", "issue_293b.json");
    EXPECT_EQ(foodTape, tape(7));
    EXPECT_EQ(totalItemsTape, tape(18, 19));
    EXPECT_EQ(hasAppleTape, tape(false, true)); // Got an apple!
}

GAME_TEST(Issues, Issue293c) {
    // Test that cauldrons work, and work only once. The cauldron tested is in the Barrow Downs.
    test.playTraceFromTestData("issue_293c.mm7", "issue_293c.json", [] {
        EXPECT_EQ(pParty->pCharacters[0].sResAirBase, 230); // An interesting save we have here.
        EXPECT_EQ(pParty->pCharacters[1].sResAirBase, 50);
        EXPECT_EQ(pParty->pCharacters[2].sResAirBase, 24);
        EXPECT_EQ(pParty->pCharacters[3].sResAirBase, 18);
    });

    EXPECT_EQ(pParty->pCharacters[0].sResAirBase, 230);
    EXPECT_EQ(pParty->pCharacters[1].sResAirBase, 52); // +2
    EXPECT_EQ(pParty->pCharacters[2].sResAirBase, 24);
    EXPECT_EQ(pParty->pCharacters[3].sResAirBase, 18);
}

GAME_TEST(Issues, Issue294a) {
    // Sharpmetal couldn't kill a point-blank rat. Its blades were aimed from a third of the party height but spawned at
    // half of it, so they flew parallel to the aim and over the rat.
    // Blades goes through the code shared with Acid Burst, Flying Fist and Toxic Cloud, which had the same bug.
    for (SpellId spell : {SPELL_DARK_SHARPMETAL, SPELL_EARTH_BLADES}) {
        test.prepareForNextTest();
        auto hpTape = actorTapes.hp(0);
        auto stateTape = actorTapes.aiState(0);
        auto statusTape = tapes.statusBar();
        engine->config->debug.NoActors.setValue(true);
        engine->config->debug.AllMagic.setValue(true);
        game.startNewGame();
        test.startTaping();
        prepareForBattleTest();
        engine->config->debug.NoActors.setValue(false);

        game.spawnMonster(pParty->pos + Vec3f(0, 80, 0), MONSTER_RAT_A, SPAWN_DUMMY); // Right in front of the party.
        game.castQuickSpell(0, spell);
        EXPECT_EQ(hpTape, tape(6, 0));
        EXPECT_EQ(stateTape, tape(Standing, Dying));
        EXPECT_CONTAINS(statusTape, [](std::string_view status) { return status.ends_with(" killing Giant Rat"); });
    }
}

GAME_TEST(Issues, Issue294b) {
    // Blaster shots couldn't kill a point-blank rat. They were aimed from a third of the party height but spawned at
    // half of it, so they flew parallel to the aim and over the rat.
    auto hpTape = actorTapes.hp(0);
    auto stateTape = actorTapes.aiState(0);
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    Character &shooter = pParty->pCharacters[0];
    shooter.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BLASTER));
    shooter.setSkillValue(SKILL_BLASTER, CombinedSkillValue(10, MASTERY_GRANDMASTER));

    game.spawnMonster(pParty->pos + Vec3f(0, 80, 0), MONSTER_RAT_A, SPAWN_DUMMY); // Right in front of the party.
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick();
    EXPECT_EQ(hpTape, tape(6, 0));
    EXPECT_EQ(stateTape, tape(Standing, Dying));
    EXPECT_CONTAINS(statusTape, [](std::string_view status) { return status.ends_with(" killing Giant Rat"); });
}

// 300

GAME_TEST(Prs, Pr314a) {
    // The buttons of party creation should make the party that the player asks for.
    auto screenTape = tapes.screen();
    auto faceTape = charTapes.faces();
    auto voiceTape = charTapes.voices();
    auto classTape = charTapes.classes();
    auto luckTape = charTapes.stats(ATTRIBUTE_LUCK);
    auto swordTape = charTapes.hasSkill(0, SKILL_SWORD);
    auto daggerTape = charTapes.hasSkill(0, SKILL_DAGGER);
    auto press = [&](std::string_view id) {
        game.pressGuiButton(id);
        game.tick();
    };
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_UP); // From the first stat to the last one, luck.
    game.tick();
    press("PartyCreation_FaceLeft_1"); // A new face gives back the points that the character has spent.
    press("PartyCreation_VoiceLeft_1");
    press("PartyCreation_FaceRight_0");
    press("PartyCreation_VoiceRight_0");
    for (int i = 0; i < 11; i++)
        press("PartyCreation_Plus"); // Up to the maximum.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();
    for (int i = 0; i < 7; i++)
        press("PartyCreation_Plus"); // Until there are no points left.
    Class classes[] = {CLASS_MONK, CLASS_RANGER, CLASS_DRUID, CLASS_KNIGHT};
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(platformKeyForDigit(i + 1));
        game.tick();
        press(fmt::format("PartyCreation_Class{}", std::to_underlying(classes[i])));
        press("PartyCreation_AvailableSkill0");
        press("PartyCreation_AvailableSkill1");
    }
    press("PartyCreation_RemoveSkill4_0");
    press("PartyCreation_AvailableSkill2");
    press("PartyCreation_Minus");
    press("PartyCreation_Plus");
    game.pressGuiButton("PartyCreation_OK");
    game.skipLoadingScreen();

    EXPECT_EQ(screenTape, tape(SCREEN_PARTY_CREATION, SCREEN_GAME));
    EXPECT_EQ(faceTape, tape({17, 3, 14, 10}, {17, 2, 14, 10}, {18, 2, 14, 10}));
    EXPECT_EQ(voiceTape.frontBack(), tape({17, 3, 14, 10}, {19, 1, 14, 10}));
    EXPECT_EQ(classTape.back(), tape(CLASS_MONK, CLASS_RANGER, CLASS_DRUID, CLASS_KNIGHT));
    EXPECT_EQ(luckTape.back(), tape(20, 16, 7, 7));
    EXPECT_CONTAINS(luckTape, AccessibleVector<int>({19, 16, 7, 7})); // By the minus button.
    EXPECT_EQ(swordTape, tape(true, false, true, false)); // The knight had it, the monk got it and lost it again.
    EXPECT_EQ(daggerTape, tape(false, true));
}

GAME_TEST(Prs, Pr314b) {
    // A right click on a button of party creation should explain the button.
    auto textTape = tapes.allGUIWindowsText();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    test.startTaping();
    for (auto [id, text] : {std::pair("PartyCreation_Class0", localization->classDescription(CLASS_KNIGHT)),
                            std::pair("PartyCreation_AvailableSkill0", localization->skillDescription(SKILL_AXE)),
                            std::pair("PartyCreation_Plus", localization->str(LSTR_ADDS_A_POINT_FROM_THE_HIGHLIGHTED_SKILL))}) {
        game.hoverGuiButton(id);
        game.tick();
        game.pressButton(BUTTON_RIGHT);
        game.tick();
        EXPECT_CONTAINS(textTape.back(), text);
        game.releaseButton(BUTTON_RIGHT);
        game.tick();
    }
}

GAME_TEST(Issues, Issue315) {
    test.loadGameFromTestData("issue_315.mm7");
    game.startNewGame(); // This shouldn't crash.
}

GAME_TEST(Issues, Issue331) {
    // Riding from the Tularean Forest stables to Harmondale overflowed a buffer when Harmondale loaded. The map load
    // looked up object flags by sprite id instead of object desc id, so a sword left on the ground was removed too.
    auto mapTape = tapes.map();
    auto daysTape = tapes.custom([] { return pParty->GetPlayingTime().toDays(); });
    auto groundSwordsTape = tapes.custom([] {
        return static_cast<int>(std::ranges::count_if(pSpriteObjects, [](const SpriteObject &sprite) {
            return sprite.uObjectDescID != 0 && sprite.containing_item.itemId == ITEM_CRUDE_LONGSWORD;
        }));
    });
    game.startNewGame();
    game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_CRUDE_LONGSWORD));
    game.pressAndReleaseButton(BUTTON_LEFT, 240, 170); // A click in the viewport drops the held item.
    game.tick();

    // Walk off the north edge into Tularean Forest, five days on foot, which puts the Harmondale coach on the schedule.
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(10); // The party walks off the edge and the travel window opens.
    game.releaseKey(PlatformKey::KEY_UP);
    game.pressGuiButton("Transition_Yes");
    game.tick();
    game.skipLoadingScreen();
    game.tick();

    game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(-2638, -6646, 1152), 312); // In front of Hu's Stallions.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(2);
    game.pressGuiButton("HouseDialogue_Option2"); // Two days to Harmondale.
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_TULAREAN_FOREST, MAP_HARMONDALE));
    EXPECT_EQ(daysTape, tape(0, 5, 7));
    EXPECT_EQ(groundSwordsTape, tape(1, 0, 1));
}

GAME_TEST(Prs, Pr347) {
    // Shops didn't work as shops, the house table's shop types weren't read.
    auto tridentTape = tapes.hasItem(ITEM_TRIDENT);
    auto itemsTape = tapes.totalItemCount();
    auto goldTape = tapes.gold();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    Item trident(ITEM_TRIDENT);
    trident.SetIdentified();
    pParty->standartItemsInShops[HOUSE_WEAPON_SHOP_EMERALD_ISLAND][0] = trident;
    pParty->PartyTimes.shopNextRefreshTime[HOUSE_WEAPON_SHOP_EMERALD_ISLAND] = pParty->GetPlayingTime() + Duration::fromDays(1); // So that the shop keeps the trident.
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 60, 180); // On the trident, tall enough to cover this spot wherever the rack hangs it.
    game.tick();
    EXPECT_EQ(tridentTape, tape(false, true));
    EXPECT_EQ(itemsTape.delta(), +1);
    EXPECT_EQ(goldTape.delta(), -150);
}

GAME_TEST(Issues, Issue355_2520) {
    // EVENT_CastSpell damage to characters (fire bolts in temple of the moon for example) doesnt match GOG.
    // GOG: 6-2. OpenEnroth: 9-5.
    auto healthTape = charTapes.hps();
    auto fireboltColZ = tapes.custom([]() {
        std::vector<float> zValues;
        for (const auto& obj : pSpriteObjects)
            if (obj.spriteId == SPRITE_SPELL_FIRE_FIRE_BOLT_IMPACT)
                zValues.push_back(obj.vPosition.z);
        return zValues;
    });

    test.playTraceFromTestData("issue_355.mm7", "issue_355.json");
    auto damageRange = healthTape.reverse().adjacentDeltas().flatten().filter([] (int damage) { return damage > 0; }).minMax();
    // 2d3+0 with a sequential engine can't roll 2 or 6, so all values should be in [3, 5]. Luck roll can drop this to 1/2...
    EXPECT_EQ(damageRange, tape(2 /*1*/, 5));

    // 2520: Fire traps in Temple of the Moon aim at the floor instead of the opposite walls
    // floor level is -96 so make sure everything is above that
    EXPECT_GE(fireboltColZ.flatten().min(), -95);
}

GAME_TEST(Issues, Issue388) {
    // Clicking Play in a tavern's Arcomage menu crashed.
    auto arcomageTape = tapes.custom([] { return !!pArcomageGame->isInProgress(); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pCharacters[0].inventory.add(Item(ITEM_QUEST_ARCOMAGE_DECK));
    test.startTaping();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House, Harmondale's tavern.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc0"); // Corbie, the innkeeper.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option3"); // Play Arcomage.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Play.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Arcomage asks to press it again.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.tick(); // The board closes a frame after that.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the game's result.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the Arcomage menu.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the innkeeper's topics.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the tavern.
    game.tick();
    EXPECT_EQ(arcomageTape, tape(false, true, false)); // We've played arcomage.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAME)); // And returned to game screen.
    EXPECT_EQ(pArcomageGame->_gameOver, 1); // With arcomage exit flag.
}

GAME_TEST(Issues, Issue395) {
    // Check that learning skill works as intended.
    auto expTape = charTapes.experiences();
    auto learningTape = charTapes.skillLevels(SKILL_LEARNING);
    test.playTraceFromTestData("issue_395.mm7", "issue_395.json");
    EXPECT_EQ(expTape.frontBack(), tape({100, 100, 100, 100}, {214, 228, 237, 258}));
    EXPECT_EQ(learningTape, tape({0, 4, 6, 10}));
}

// 400

GAME_TEST(Issues, Issue402) {
    // Attacking while wearing wetsuits shouldn't assert.
    auto checkCharactersWearWetsuits = [] {
        for (int i = 0; i < 4; i++)
            EXPECT_TRUE(pParty->pCharacters[i].wearsItem(ITEM_QUEST_WETSUIT));
    };

    test.playTraceFromTestData("issue_402.mm7", "issue_402.json", [&] {
        checkCharactersWearWetsuits();
    });
    checkCharactersWearWetsuits();
}

GAME_TEST(Issues, Issue403_970) {
    // Entering Lincoln shouldn't crash.
    auto mapTape = tapes.map();
    test.playTraceFromTestData("issue_403.mm7", "issue_403.json");
    EXPECT_EQ(mapTape, tape(MAP_SHOALS, MAP_LINCOLN)); // Shoals -> Lincoln.

    // #970: Armor Class is wrong.
    EXPECT_EQ(pParty->pCharacters[0].GetActualAC(), 10);
    EXPECT_EQ(pParty->pCharacters[1].GetActualAC(), 5);
    EXPECT_EQ(pParty->pCharacters[2].GetActualAC(), 10);
    EXPECT_EQ(pParty->pCharacters[3].GetActualAC(), 7);
}

GAME_TEST(Issues, Issue405) {
    // FPS affects effective recovery time.
    auto runTrace = [&] {
        engine->config->debug.AllMagic.setValue(true);
        test.loadGameFromTestData("issue_405.mm7");
        game.castSpell(0, SPELL_FIRE_IMMOLATION);
    };

    // 100ms/frame
    test.prepareForNextTest(100, RANDOM_ENGINE_SEQUENTIAL);
    runTrace();
    game.tick(10);
    EXPECT_TRUE(pParty->pPartyBuffs[PARTY_BUFF_IMMOLATION].Active());
    Duration firstRemainingRecovery = pParty->pCharacters[0].timeToRecovery;

    // 10ms/frame
    test.prepareForNextTest(10, RANDOM_ENGINE_SEQUENTIAL);
    runTrace();
    game.tick(100);
    EXPECT_TRUE(pParty->pPartyBuffs[PARTY_BUFF_IMMOLATION].Active());
    Duration secondRemainingRecovery = pParty->pCharacters[0].timeToRecovery;

    EXPECT_EQ(firstRemainingRecovery, secondRemainingRecovery);
}

GAME_TEST(Issues, Issue408_970_996) {
    // Testing that the gameover loop works.
    // Trace enters throne room - resurecta - final task and exits gameover loop.
    auto screenTape = tapes.screen();
    auto mapTape = tapes.map();
    auto certTape = tapes.custom([] { return ufs->exists("MM7_Win.Pcx"); });
    auto messageBoxesTape = tapes.messageBoxes();
    test.playTraceFromTestData("issue_408.mm7", "issue_408.json");
    // we should return to game screen
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAMEOVER_WINDOW, SCREEN_GAME));
    // windowlist size should be 1
    EXPECT_TRUE(gameScreen()->overlays().empty());
    // should have saved a winner cert tex
    EXPECT_GT(certTape.size(), 1);
    // we should be teleported to harmondale
    EXPECT_EQ(mapTape, tape(MAP_CASTLE_LAMBENT, MAP_HARMONDALE));
    // ending message box was displayed.
    auto flatMessageBoxes = messageBoxesTape.flatten();
    EXPECT_EQ(flatMessageBoxes.size(), 1);
    EXPECT_TRUE(flatMessageBoxes.front().starts_with("Congratulations Adventurer"));

    // #970: Armor Class is wrong.
    // #996: Wrong attack damage when dual wielding blaster and offhand weapon.
    // hp
    EXPECT_EQ(pParty->pCharacters[0].GetHealth(), 1240);
    EXPECT_EQ(pParty->pCharacters[1].GetHealth(), 397);
    EXPECT_EQ(pParty->pCharacters[2].GetHealth(), 307);
    EXPECT_EQ(pParty->pCharacters[3].GetHealth(), 285);
    // sp
    EXPECT_EQ(pParty->pCharacters[0].GetMana(), 0);
    EXPECT_EQ(pParty->pCharacters[1].GetMana(), 77);
    EXPECT_EQ(pParty->pCharacters[2].GetMana(), 57);
    EXPECT_EQ(pParty->pCharacters[3].GetMana(), 543);
    // ac
    EXPECT_EQ(pParty->pCharacters[0].GetActualAC(), 137);
    EXPECT_EQ(pParty->pCharacters[1].GetActualAC(), 128);
    EXPECT_EQ(pParty->pCharacters[2].GetActualAC(), 87);
    EXPECT_EQ(pParty->pCharacters[3].GetActualAC(), 92);
    // attack
    EXPECT_EQ(pParty->pCharacters[0].GetActualAttack(false), 75);
    EXPECT_EQ(pParty->pCharacters[1].GetActualAttack(false), 100);
    EXPECT_EQ(pParty->pCharacters[2].GetActualAttack(false), 96);
    EXPECT_EQ(pParty->pCharacters[3].GetActualAttack(false), 97);
    // dmg
    EXPECT_EQ(pParty->pCharacters[0].GetMeleeDamageString(), "32 - 61");
    EXPECT_EQ(pParty->pCharacters[1].GetMeleeDamageString(), "17 - 37");
    EXPECT_EQ(pParty->pCharacters[2].GetMeleeDamageString(), "17 - 37");
    EXPECT_EQ(pParty->pCharacters[3].GetMeleeDamageString(), "17 - 37");
    // shoot
    EXPECT_EQ(pParty->pCharacters[0].GetRangedAttack(), 63);
    EXPECT_EQ(pParty->pCharacters[1].GetRangedAttack(), 100);
    EXPECT_EQ(pParty->pCharacters[2].GetRangedAttack(), 96);
    EXPECT_EQ(pParty->pCharacters[3].GetRangedAttack(), 97);
    // dmg
    EXPECT_EQ(pParty->pCharacters[0].GetRangedDamageString(), "17 - 37");
    EXPECT_EQ(pParty->pCharacters[1].GetRangedDamageString(), "17 - 37");
    EXPECT_EQ(pParty->pCharacters[2].GetRangedDamageString(), "17 - 37");
    EXPECT_EQ(pParty->pCharacters[3].GetRangedDamageString(), "17 - 37");
    // skills
    auto checkSkills = [](std::initializer_list<std::pair<int, int>> numSkillPairs) {
        for (auto pair : numSkillPairs) {
            int pSkillsCount = 0;
            for (Skill j : allVisibleSkills())
                if (pParty->pCharacters[pair.first].pActiveSkills[j])
                    ++pSkillsCount;
            EXPECT_EQ(pSkillsCount , pair.second);
        }
    };
    // NB vanilla gets wrong count for character index 2 (13) - doesnt count learning
    checkSkills({ {0, 10}, {1, 11}, {2, 14}, {3, 9} });
}

GAME_TEST(Issues, Issue414) {
    // Spell failure due to curse should spend the same mana as a successful cast.
    test.prepareForNextTest(10, RANDOM_ENGINE_SEQUENTIAL);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();

    Character &character = pParty->pCharacters[0];
    character.pActiveSkills[SKILL_FIRE] = CombinedSkillValue(10, MASTERY_GRANDMASTER);
    character.mana = 100;

    // Cast while cursed — sequential RNG returns 0 for grng->random(100), which is < 50,
    // so the spell always fails due to curse.
    character.conditions.set(CONDITION_CURSED, Time::fromTicks(1));
    pushSpellOrRangedAttack(SPELL_FIRE_FIRE_SPIKE, 0, CombinedSkillValue::none(), 0);
    game.tick(1);
    int manaSpentOnFailure = 100 - character.mana;
    EXPECT_EQ(engine->_statusBar->get(), "Spell failed"); // Status bar shows failure message.

    // Cast while not cursed — spell succeeds.
    character.conditions.reset(CONDITION_CURSED);
    character.mana = 100;
    pushSpellOrRangedAttack(SPELL_FIRE_FIRE_SPIKE, 0, CombinedSkillValue::none(), 0);
    game.tick(1);
    int manaSpentOnSuccess = 100 - character.mana;
    int fireSpikeCount = std::ranges::count_if(pSpriteObjects, [](const SpriteObject &obj) {
        return obj.uSpellID == SPELL_FIRE_FIRE_SPIKE && obj.uObjectDescID != 0;
    });
    EXPECT_EQ(fireSpikeCount, 1); // One fire spike projectile was created.

    test.stopTaping();

    EXPECT_GT(manaSpentOnFailure, 0); // Mana was actually spent on failure.
    EXPECT_EQ(manaSpentOnFailure, manaSpentOnSuccess);
}

GAME_TEST(Issues, Issue415a) {
    // Paralysis prevents monsters from receiving damage. Check armageddon damage & knockback.
    // Also check that stoned monsters stay unaffected.
    test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);

    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    // Spawn a paralyzed titan & a stoned one.
    Time tomorrow = pParty->GetPlayingTime() + Duration::fromDays(1);
    Actor *paralyzedTitan = game.spawnMonster(pParty->pos + Vec3f(0, 1000, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    paralyzedTitan->buffs[ACTOR_BUFF_PARALYZED].Apply(tomorrow, MASTERY_GRANDMASTER, 0, 0, 0);
    EXPECT_FALSE(paralyzedTitan->CanAct()); // Paralyzed monsters can't act...
    EXPECT_TRUE(paralyzedTitan->CanBeDamaged()); // ...but can be damaged.
    Actor *stonedTitan = game.spawnMonster(pParty->pos + Vec3f(0, 1200, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    stonedTitan->buffs[ACTOR_BUFF_STONED].Apply(tomorrow, MASTERY_GRANDMASTER, 0, 0, 0);
    EXPECT_FALSE(stonedTitan->CanAct()); // Stoned monsters can't act...
    EXPECT_FALSE(stonedTitan->CanBeDamaged()); // ...and are invulnerable statues.
    auto hpTape = actorTapes.hps({0, 1});
    auto paralyzedTape = actorTapes.hasBuff(0, ACTOR_BUFF_PARALYZED);
    auto stonedTape = actorTapes.hasBuff(1, ACTOR_BUFF_STONED);
    auto stateTape = actorTapes.aiStates({0, 1});

    // Armageddon deals damage when its 256-tick timer runs out, wait it out.
    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    game.tick(30);
    test.stopTaping();

    EXPECT_EQ(hpTape.slice(0).delta(), -60); // Armageddon damage at GM is 60.
    EXPECT_EQ(hpTape.slice(1).delta(), 0); // The stoned titan is unfazed.
    EXPECT_CONTAINS(stateTape.slice(0), AIState::InPain); // Armageddon knockback should also affect paralyzed monsters.
    EXPECT_MISSES(stateTape.slice(1), AIState::InPain); // But not the stoned ones.
    EXPECT_EQ(paralyzedTape, tape(true)); // Stayed paralyzed the whole time.
    EXPECT_EQ(stonedTape, tape(true)); // Stayed stoned the whole time.
}

GAME_TEST(Issues, Issue415b) {
    // Paralysis prevents monsters from receiving damage from AoE spells.
    // Also check that stoned monsters stay unaffected.
    test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);

    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    // Titan #0 is the fireball's auto-picked target, paralyzed titan #1 behind it and stoned titan #2 to the side
    // only get the AoE splash.
    Time tomorrow = pParty->GetPlayingTime() + Duration::fromDays(1);
    game.spawnMonster(pParty->pos + Vec3f(0, 800, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    Actor *paralyzed = game.spawnMonster(pParty->pos + Vec3f(0, 1100, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    paralyzed->buffs[ACTOR_BUFF_PARALYZED].Apply(tomorrow, MASTERY_GRANDMASTER, 0, 0, 0);
    Actor *stoned = game.spawnMonster(pParty->pos + Vec3f(0, 900, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    stoned->buffs[ACTOR_BUFF_STONED].Apply(tomorrow, MASTERY_GRANDMASTER, 0, 0, 0);
    auto hpTape = actorTapes.hps({0, 1, 2});

    game.castQuickSpell(0, SPELL_FIRE_FIREBALL);
    game.tick(30);
    test.stopTaping();

    EXPECT_LT(hpTape.slice(0).delta(), 0); // Direct hit.
    EXPECT_LT(hpTape.slice(1).delta(), 0); // Splash damaged the paralyzed titan.
    EXPECT_EQ(hpTape.slice(2).delta(), 0); // The stoned titan is unfazed.
}

GAME_TEST(Issues, Issue415c) {
    // Paralysis prevents monsters from receiving damage for shrinking ray AoE damage.
    // Also check that stoned monsters stay unaffected.
    test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);

    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    // Same layout as in Issue415b - shrinking ray hits titan #0, paralyzed titan #1 and stoned titan #2 are in AoE range.
    Time tomorrow = pParty->GetPlayingTime() + Duration::fromDays(1);
    game.spawnMonster(pParty->pos + Vec3f(0, 800, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    Actor *paralyzed = game.spawnMonster(pParty->pos + Vec3f(0, 1000, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    paralyzed->buffs[ACTOR_BUFF_PARALYZED].Apply(tomorrow, MASTERY_GRANDMASTER, 0, 0, 0);
    Actor *stoned = game.spawnMonster(pParty->pos + Vec3f(0, 900, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
    stoned->buffs[ACTOR_BUFF_STONED].Apply(tomorrow, MASTERY_GRANDMASTER, 0, 0, 0);
    auto shrinkTape = actorTapes.haveBuffs({0, 1, 2}, ACTOR_BUFF_SHRINK);

    game.castQuickSpell(0, SPELL_DARK_SHRINKING_RAY);
    game.tick(30);
    test.stopTaping();

    EXPECT_CONTAINS(shrinkTape.slice(0), true); // Direct hit shrunk titan #0.
    EXPECT_CONTAINS(shrinkTape.slice(1), true); // AoE shrunk the paralyzed titan.
    EXPECT_MISSES(shrinkTape.slice(2), true); // The stoned titan is unfazed.
}

GAME_TEST(Issues, Issue415d) {
    // Paralyzed monsters couldn't be targeted by melee attacks. Also check stoned monsters.
    for (ActorBuff buff : {ACTOR_BUFF_PARALYZED, ACTOR_BUFF_STONED}) {
        test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);

        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        prepareForBattleTest();
        engine->config->debug.NoActors.setValue(false);

        Character &char0 = pParty->pCharacters[0];
        char0.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_CHAMPION_SWORD));
        char0.setSkillValue(SKILL_SWORD, CombinedSkillValue(10, MASTERY_EXPERT));

        // Titan #0 to the left of the party is the closest-monster fallback bait, buffed titan #1 stands to the
        // right, slightly further away but still within melee reach.
        game.spawnMonster(pParty->pos + Vec3f(-200, 300, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
        Actor *buffed = game.spawnMonster(pParty->pos + Vec3f(220, 380, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
        buffed->buffs[buff].Apply(pParty->GetPlayingTime() + Duration::fromDays(1), MASTERY_GRANDMASTER, 0, 0, 0);
        auto hpTape = actorTapes.hps({0, 1});
        game.pointMouseAtActor(1);

        // Swing at the titan under the cursor until one of the titans is hit.
        for (int i = 0; i < 30 && pActors[0].hp == pActors[0].monsterInfo.hp && pActors[1].hp == pActors[1].monsterInfo.hp; i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_A);
            game.tick(5);
        }
        test.stopTaping();

        if (buff == ACTOR_BUFF_PARALYZED) {
            EXPECT_LT(hpTape.slice(1).delta(), 0); // Paralyzed titan under the cursor was hit. Before the fix melee went for titan #0.
            EXPECT_EQ(hpTape.slice(0).delta(), 0); // The closest titan wasn't touched.
        } else {
            EXPECT_EQ(hpTape.slice(1).delta(), 0); // Stoned titan under the cursor is not a valid target...
            EXPECT_LT(hpTape.slice(0).delta(), 0); // ...so melee went for the closest titan.
        }
    }
}

GAME_TEST(Issues, Issue415e) {
    // Paralyzed monsters couldn't be targeted by targeted spells. Also check stoned monsters.
    for (ActorBuff buff : {ACTOR_BUFF_PARALYZED, ACTOR_BUFF_STONED}) {
        test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);

        engine->config->debug.NoActors.setValue(true);
        engine->config->debug.AllMagic.setValue(true);
        game.startNewGame();
        test.startTaping();
        prepareForBattleTest();
        engine->config->debug.NoActors.setValue(false);

        // Same layout as in Issue415d - the titans are on the opposite sides of the view, so the bolt's flight path
        // to one always clears the other.
        game.spawnMonster(pParty->pos + Vec3f(-200, 300, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
        Actor *buffed = game.spawnMonster(pParty->pos + Vec3f(220, 380, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
        buffed->buffs[buff].Apply(pParty->GetPlayingTime() + Duration::fromDays(1), MASTERY_GRANDMASTER, 0, 0, 0);
        auto hpTape = actorTapes.hps({0, 1});
        game.pointMouseAtActor(1);

        game.castQuickSpell(0, SPELL_WATER_ICE_BOLT);
        game.tick(30);
        test.stopTaping();

        if (buff == ACTOR_BUFF_PARALYZED) {
            EXPECT_LT(hpTape.slice(1).delta(), 0); // Ice bolt hit the paralyzed titan under the cursor. Before the fix it flew at titan #0.
            EXPECT_EQ(hpTape.slice(0).delta(), 0); // The closest titan wasn't hit.
        } else {
            EXPECT_EQ(hpTape.slice(1).delta(), 0); // Stoned titan under the cursor is not a valid target...
            EXPECT_LT(hpTape.slice(0).delta(), 0); // ...so the bolt flew at the closest titan.
        }
    }
}

GAME_TEST(Issues, Issue416) {
    // Dragons in the narrow part of The Dragon Caves were pushed underground, where they still blocked the way.
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.NoDamage.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_DRAGON_CAVES, Vec3f(-1291, 663, 1), 270);
    engine->config->debug.NoActors.setValue(false);
    int dragonId = game.spawnMonster(Vec3f(-1300, -700, 0), MONSTER_DRAGON_A)->id;
    auto heightTape = actorTapes.custom(dragonId, [](const Actor &actor) { return actor.pos.z; });
    test.startTaping();
    game.tick(60); // The dragon squeezes toward the party and shoots at it.
    EXPECT_GT(heightTape.min(), -5); // The floor is at 0 here, and a dragon that squeezes through can dip a few units into it.
}

GAME_TEST(Issues, Issue417a) {
    // Testing that portal nodes looping doesnt assert.
    test.playTraceFromTestData("issue_417a.mm7", "issue_417a.json");
}

GAME_TEST(Issues, Issue417b) {
    // Testing that portal nodes looping doesnt assert.
    test.playTraceFromTestData("issue_417b.mm7", "issue_417b.json");
}

static void check427Buffs(const char *ctx, std::initializer_list<int> players, bool hasBuff) {
    for (int character : players) {
        for (CharacterBuff buff : {CHARACTER_BUFF_BLESS, CHARACTER_BUFF_PRESERVATION, CHARACTER_BUFF_HAMMERHANDS, CHARACTER_BUFF_PAIN_REFLECTION}) {
            EXPECT_EQ(pParty->pCharacters[character].pCharacterBuffs[buff].Active(), hasBuff)
                << "(with ctx=" << ctx << ", character=" << character << ", buff=" << std::to_underlying(buff) << ")";
        }
    }
}

GAME_TEST(Issues, Issue427a) {
    // Test that some of the buff spells that start to affect whole party starting from certain mastery work correctly.
    // In this test mastery is not enough for the whole party buff.
    test.playTraceFromTestData("issue_427a.mm7", "issue_427a.json");

    // Check that spell targeting works correctly - 1st char is getting the buffs.
    check427Buffs("a", {0}, true);
    check427Buffs("a", {1, 2, 3}, false);
}

GAME_TEST(Issues, Issue427b_528) {
    // Test that some of the buff spells that start to affect whole party starting from certain mastery work correctly.
    // In this test mastery is enough for the whole party.
    auto manaTape = charTapes.mp(2);
    test.playTraceFromTestData("issue_427b.mm7", "issue_427b.json");

    // Check that all character have buffs.
    check427Buffs("b", {0, 1, 2, 3}, true);

    // #528: Check that spells that target single character or entire party depending on mastery drain mana.
    EXPECT_EQ(manaTape.delta(), -60);
}

GAME_TEST(Issues, Issue442) {
    // Test that regular UI is blocked on spell cast.
    auto blessTape = charTapes.hasBuff(1, CHARACTER_BUFF_BLESS);
    test.playTraceFromTestData("issue_442.mm7", "issue_442.json");
    EXPECT_EQ(blessTape, tape(false, true));
}

GAME_TEST(Prs, Pr469) {
    // Assert when using Quick Spell button when spell is not set.
    test.playTraceFromTestData("pr_469.mm7", "pr_469.json", [] {
        for (int i = 0; i < 4; i++)
            EXPECT_EQ(pParty->pCharacters[i].uQuickSpell, SPELL_NONE);
    });
}

GAME_TEST(Issues, Issue488) {
    // Test that Mass Distortion spell works.
    auto actorHpTape = actorTapes.hp(24);
    test.playTraceFromTestData("issue_488.mm7", "issue_488.json");
    EXPECT_EQ(actorHpTape, tape(3, 2));
}

GAME_TEST(Issues, Issue489) {
    // Test that AOE version of Shrinking Ray spell works.
    auto chibisTape = actorTapes.countByBuff(ACTOR_BUFF_SHRINK);
    test.playTraceFromTestData("issue_489.mm7", "issue_489.json");
    EXPECT_EQ(chibisTape, tape(0, 20));
}

GAME_TEST(Issues, Issue490) {
    // Check that Poison Spray sprites are moving and doing damage.
    auto experienceTape = charTapes.experience(0);
    test.playTraceFromTestData("issue_490.mm7", "issue_490.json");
    EXPECT_EQ(experienceTape, tape(279, 285));
}

GAME_TEST(Issues, Issue491) {
    // Pressing Escape in the Lloyd's Beacon book crashed, because casting the spell opened the book twice.
    auto screenTape = tapes.screen();
    auto soundsTape = tapes.sounds();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.castSpell(0, SPELL_WATER_LLOYDS_BEACON);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_BOOKS, SCREEN_GAME));
    auto bookSounds = soundsTape.flatten().filter([](SoundId sound) { return sound == SOUND_openbook || sound == SOUND_closebook; });
    EXPECT_EQ(bookSounds, tape(SOUND_openbook, SOUND_closebook, SOUND_openbook, SOUND_closebook)); // The spellbook, then Lloyd's book.
}

GAME_TEST(Issues, Issue492) {
    // Souldrinker cast from the spellbook didn't affect any of the monsters in sight.
    auto experiencesTape = charTapes.experiences();
    auto hpsTape = charTapes.hps();
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        character.health = 1;
    engine->config->debug.NoActors.setValue(false);
    int leftId = game.spawnMonster(pParty->pos + Vec3f(-200, 1000, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_DUMMY | SPAWN_FRIENDLY)->id;
    int rightId = game.spawnMonster(pParty->pos + Vec3f(200, 1000, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_DUMMY | SPAWN_FRIENDLY)->id;
    int behindId = game.spawnMonster(pParty->pos - Vec3f(0, 1000, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_DUMMY | SPAWN_FRIENDLY)->id;
    auto actorHpsTape = actorTapes.hps({leftId, rightId, behindId});
    test.startTaping();
    game.castSpell(3, SPELL_DARK_SOULDRINKER);
    game.tick();
    EXPECT_LT(actorHpsTape.slice(0).delta(), 0);
    EXPECT_LT(actorHpsTape.slice(1).delta(), 0);
    EXPECT_EQ(actorHpsTape.slice(2).delta(), 0); // Out of sight.
    for (int i = 0; i < 4; i++)
        EXPECT_EQ(experiencesTape.slice(i).delta(), 4);
    EXPECT_EQ(hpsTape, tape({1, 1, 1, 1}, {45, 39, 35, 22})); // The party drinks the souls and is back at full health.
}
