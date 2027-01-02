#include <unordered_set>
#include <string>
#include <string_view>
#include <algorithm>
#include <utility>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Arcomage/Arcomage.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/GUIProgressBar.h"

#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/NPCTable.h"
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

#include "Utility/Lambda.h"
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
    EXPECT_LT(goblinHpTape.delta(), 0); // The fireball hit the goblin.
    EXPECT_LT(hpsTape.delta().max(), 0); // And hurt everyone in the party.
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
    EXPECT_EQ(current_screen_type, SCREEN_LOADGAME);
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
    // Fire and air resistances weren't reset in a new game. All of them should be.
    auto fireTape = charTapes.resistances(ATTRIBUTE_RESIST_FIRE);
    auto airTape = charTapes.resistances(ATTRIBUTE_RESIST_AIR);
    auto waterTape = charTapes.resistances(ATTRIBUTE_RESIST_WATER);
    auto earthTape = charTapes.resistances(ATTRIBUTE_RESIST_EARTH);
    auto mindTape = charTapes.resistances(ATTRIBUTE_RESIST_MIND);
    auto bodyTape = charTapes.resistances(ATTRIBUTE_RESIST_BODY);
    game.startNewGame();
    for (Character &character : pParty->pCharacters) {
        character.sResFireBase = character.sResAirBase = character.sResWaterBase = 10;
        character.sResEarthBase = character.sResMindBase = character.sResBodyBase = 10;
        character.sResFireBonus = character.sResAirBonus = character.sResWaterBonus = 20;
        character.sResEarthBonus = character.sResMindBonus = character.sResBodyBonus = 20;
    }
    test.startTaping();
    game.startNewGame();
    EXPECT_EQ(fireTape, tape({35, 30, 30, 30}, {5, 0, 0, 0})); // Zoltan is a goblin, goblins get +5 to fire and air resistance.
    EXPECT_EQ(airTape, tape({35, 30, 30, 30}, {5, 0, 0, 0}));
    EXPECT_EQ(waterTape, tape({30, 30, 35, 30}, {0, 0, 5, 0})); // Serena is a dwarf, dwarves get +5 to water and earth resistance.
    EXPECT_EQ(earthTape, tape({30, 30, 35, 30}, {0, 0, 5, 0}));
    EXPECT_EQ(mindTape, tape({30, 30, 30, 40}, {0, 0, 0, 10})); // Alexis is an elf, elves get +10 to mind resistance.
    EXPECT_EQ(bodyTape, tape({30, 35, 30, 30}, {0, 5, 0, 0})); // Roderick is a human, humans get +5 to body resistance.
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
        game.pressGuiButton("GameMenu_Controls"); // Open the controls menu.
        game.tick(2); // The controls menu opens a frame after the click.
        game.pressGuiButton("GameOptions_KeyBindings"); // Open the key bindings from there.
        game.tick(2);
    };
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Open the game menu.
    game.tick();
    openKeyBindings();
    game.pressGuiButton("KeyBinding_Key3"); // Select the key for turning right. The next key press replaces it.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_H); // Turn right with H from now on.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Go back to the game menu, this saves the new key.
    game.tick(2); // The key bindings menu closes a frame after Escape is pressed.
    openKeyBindings();
    game.pressGuiButton("KeyBinding_Default"); // Bring back the default keys.
    game.tick(2);
    EXPECT_EQ(rightTape, tape(PlatformKey::KEY_RIGHT, PlatformKey::KEY_H, PlatformKey::KEY_RIGHT)); // Turning right is on the right arrow again.
}

GAME_TEST(Issues, Issue272b) {
    // Check you cant leave menu with conflicting keys.
    test.playTraceFromTestData("issue_272b.mm7", "issue_272b.json");
    EXPECT_EQ(current_screen_type, SCREEN_KEYBOARD_OPTIONS);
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
    // Paying a part of the fine at a town hall took the same amount again on every frame.
    auto fineTape = tapes.custom([] { return pParty->GetFine(); });
    auto goldTape = tapes.gold();
    game.startNewGame();
    pParty->SetFine(1000);
    pParty->SetGold(2000);
    test.startTaping();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90); // In front of the door of Harmondale's town hall.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Pay Fine.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(5); // The payment goes through, and the frames after it shouldn't take it again.
    EXPECT_EQ(fineTape, tape(1000, 999));
    EXPECT_EQ(goldTape, tape(2000, 1999));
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
    // The party should start with the faces, voices, classes, skills and stats that were picked in party creation.
    auto screenTape = tapes.screen();
    auto faceTape = charTapes.faces();
    auto voiceTape = charTapes.voices();
    auto classTape = charTapes.classes();
    auto luckTape = charTapes.stats(ATTRIBUTE_LUCK);
    auto swordTape = charTapes.haveSkills(SKILL_SWORD);
    auto daggerTape = charTapes.haveSkills(SKILL_DAGGER);
    auto monkSwordTape = charTapes.hasSkill(0, SKILL_SWORD);
    auto press = [&](std::string_view id) {
        game.pressGuiButton(id);
        game.tick();
    };
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_UP); // Wraps around from the first character's might to the last character's luck. Luck stays selected when the character changes.
    game.tick();
    press("PartyCreation_FaceLeft1"); // The second character gets another face, which gives back the points spent on their stats.
    press("PartyCreation_VoiceLeft1"); // And another voice.
    press("PartyCreation_FaceRight0"); // The first character gets another face and their points back too, and is now the selected one.
    press("PartyCreation_VoiceRight0"); // And another voice.
    for (int i = 0; i < 11; i++)
        press("PartyCreation_Plus"); // Raises the first character's luck to the maximum.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Selects the second character.
    game.tick();
    for (int i = 0; i < 7; i++)
        press("PartyCreation_Plus"); // Spends the rest of the points on the second character's luck.
    int classButtons[] = {7, 2, 4, 0}; // Monk, ranger, druid and knight.
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(platformKeyForDigit(i + 1)); // Selects the character.
        game.tick();
        press(fmt::format("PartyCreation_Class{}", classButtons[i])); // The new class comes with two skills of its own.
        press("PartyCreation_AvailableSkill0"); // The other two are picked from the list of nine.
        press("PartyCreation_AvailableSkill1");
    }
    press("PartyCreation_RemoveSkill4_0"); // Takes the sword skill from the monk, who is now the selected one.
    press("PartyCreation_AvailableSkill2"); // The monk learns the dagger instead.
    press("PartyCreation_Minus"); // Takes a point from the monk's luck.
    press("PartyCreation_Plus"); // Puts it back. The game doesn't start while there are points left.
    game.pressGuiButton("PartyCreation_OK");
    game.skipLoadingScreen();

    EXPECT_EQ(screenTape, tape(SCREEN_PARTY_CREATION, SCREEN_GAME));
    EXPECT_EQ(faceTape, tape({17, 3, 14, 10}, {17, 2, 14, 10}, {18, 2, 14, 10}));
    EXPECT_EQ(voiceTape.frontBack(), tape({17, 3, 14, 10}, {19, 1, 14, 10}));
    EXPECT_EQ(classTape.back(), tape(CLASS_MONK, CLASS_RANGER, CLASS_DRUID, CLASS_KNIGHT));
    EXPECT_EQ(luckTape.back(), tape(20, 16, 7, 7));
    EXPECT_CONTAINS(luckTape, tape(19, 16, 7, 7)); // The minus button took one point.
    EXPECT_EQ(monkSwordTape, tape(true, false, true, false)); // The first character has the sword skill as a knight, loses it on becoming a monk, picks it and gives it up again.
    EXPECT_EQ(swordTape.back(), tape(false, true, false, true)); // The ranger picked it, and every knight has it.
    EXPECT_EQ(daggerTape.back(), tape(true, true, true, false)); // The monk and the ranger picked it, and every druid has it.
}

GAME_TEST(Prs, Pr314b) {
    // Holding the right mouse button on a class, a skill, plus, minus, Clear or OK in party creation should show
    // a popup that describes it.
    auto textTape = tapes.allGUIWindowsText();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    test.startTaping();
    for (auto [id, text] : {std::pair("PartyCreation_Class0", localization->classDescription(CLASS_KNIGHT)),
                            std::pair("PartyCreation_Class5", localization->classDescription(CLASS_SORCERER)),
                            std::pair("PartyCreation_Class8", localization->classDescription(CLASS_THIEF)),
                            std::pair("PartyCreation_AvailableSkill0", localization->skillDescription(SKILL_AXE)), // The selected character is a knight, so the list has a knight's skills.
                            std::pair("PartyCreation_AvailableSkill4", localization->skillDescription(SKILL_SHIELD)),
                            std::pair("PartyCreation_AvailableSkill8", localization->skillDescription(SKILL_ARMSMASTER)),
                            std::pair("PartyCreation_Minus", localization->str(LSTR_SUBTRACTS_A_POINT_FROM_THE_HIGHLIGHTED)),
                            std::pair("PartyCreation_Plus", localization->str(LSTR_ADDS_A_POINT_FROM_THE_HIGHLIGHTED_SKILL)),
                            std::pair("PartyCreation_Clear", localization->str(LSTR_CLEARS_ALL_PARTY_STATS_AND_SKILLS)),
                            std::pair("PartyCreation_OK", localization->str(LSTR_CLICK_HERE_TO_ACCEPT_THIS_PARTY_AND))}) {
        game.hoverGuiButton(id);
        game.tick();
        game.pressButton(BUTTON_RIGHT);
        game.tick();
        EXPECT_CONTAINS(textTape.back(), text);
        game.releaseButton(BUTTON_RIGHT);
        game.tick();
        EXPECT_MISSES(textTape.back(), text);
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
    // Clicking a weapon on a shop's rack buys it.
    auto houseTape = tapes.house();
    auto dialogueTape = tapes.dialogueType();
    auto tridentTape = tapes.hasItem(ITEM_TRIDENT);
    auto itemsTape = tapes.totalItemCount();
    auto goldTape = tapes.gold();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    Item trident(ITEM_TRIDENT);
    trident.SetIdentified();
    pParty->standartItemsInShops[HOUSE_WEAPON_SHOP_EMERALD_ISLAND][0] = trident;
    pParty->PartyTimes.shopNextRefreshTime[HOUSE_WEAPON_SHOP_EMERALD_ISLAND] = pParty->GetPlayingTime() + Duration::fromDays(1); // Buy Standard would restock the shop otherwise.
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the door of The Knight's Blade.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 60, 180); // On the trident, tall enough to cover this spot wherever the rack hangs it.
    game.tick();
    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_WEAPON_SHOP_EMERALD_ISLAND));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_STANDARD));
    EXPECT_EQ(tridentTape, tape(false, true));
    EXPECT_EQ(itemsTape.delta(), +1); // Bought smth.
    EXPECT_EQ(goldTape.delta(), -150); // Spent on items.
}

GAME_TEST(Issues, Issue355) {
    // Fire bolts from the traps in the Temple of the Moon dealt 5 to 9 points of damage, and not 2 to 6.
    auto hpTape = charTapes.hps();
    game.startNewGame();
    game.teleportTo(MAP_TEMPLE_OF_THE_MOON, Vec3f(-2608, 7473, -96), 90); // Between two traps that shoot at each other, nearer to one so that their bolts don't land in the same frame.
    for (Character &character : pParty->pCharacters) {
        character.health = 1000; // Enough to survive all the bolts.
        character._stats[ATTRIBUTE_LUCK] = 0; // We don't want luck rolls that decrease damage dealt.
    }
    test.startTaping();
    game.tick(2000); // Each trap hits the party about 40 times.

    auto damageTape = hpTape.reverse().adjacentDeltas().flatten().filter(_1 != 0);
    EXPECT_EQ(damageTape.minMax(), tape(2, 6)); // Two dice with three sides each.
}

GAME_TEST(Issues, Issue388) {
    // Clicking Play in a tavern's Arcomage menu crashed.
    auto arcomageTape = tapes.custom([] { return !!pArcomageGame->_gameInProgress; });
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
    game.tick(); // Arcomage closes and hands back to the tavern.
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

GAME_TEST(Issues, Issue403) {
    // The game crashed inside the Lincoln, because a few of the ship's faces don't have any vertices.
    auto mapTape = tapes.map();
    game.startNewGame();
    game.teleportTo(MAP_SHOALS, Vec3f(-6974, 5435, 225), 167); // In front of the Lincoln.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Transition_Yes"); // Enters the ship.
    game.tick();
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_SHOALS, MAP_LINCOLN)); // Shoals -> Lincoln.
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

GAME_TEST(Issues, Issue408) {
    // The game crashed on the winner's certificate when the party completed the final task.
    auto screenTape = tapes.screen();
    auto mapTape = tapes.map();
    auto posTape = tapes.custom([] { return pParty->pos; });
    auto certTape = tapes.custom([] { return ufs->exists("MM7_Win.Pcx"); });
    auto overthrusterTape = tapes.hasItem(ITEM_QUEST_OSCILLATION_OVERTHRUSTER);
    auto movieTape = tapes.movies();
    auto textsTape = tapes.allGUIWindowsText();
    auto messageBoxesTape = tapes.messageBoxes();
    game.startNewGame();
    pParty->_questBits.set(QBIT_LIGHT_PATH); // Castle Lambent locks its throne room for everyone else.
    pParty->pCharacters[0].inventory.add(Item(ITEM_QUEST_OSCILLATION_OVERTHRUSTER));
    NPCData &resurectra = pNPCStats->pNPCData[80];
    resurectra.house = HOUSE_CASTLE_LAMBENT_THRONE_ROOM;
    resurectra.dialogue_2_evt_id = 170; // Final Task.
    test.startTaping();
    game.teleportTo(MAP_CASTLE_LAMBENT, Vec3f(-3456, 12650, 1121), 90); // In front of the throne room's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc1"); // Resurectra. Gavin Magnus comes first.
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Final Task.
    game.tick(2); // The certificate takes a frame of its own to draw.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Brings up the congratulations.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.skipLoadingScreen(); // The certificate closes and Harmondale loads.
    EXPECT_EQ(overthrusterTape, tape(true, false)); // Resurectra took it.
    EXPECT_CONTAINS(movieTape.flatten(), "Endgame 1 Good");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAMEOVER_WINDOW, SCREEN_GAME)); // Back in the game.
    EXPECT_EQ(lWindowList.size(), 1); // Only the game's own window is left.
    EXPECT_EQ(certTape, tape(false, true)); // Should have saved a winner's certificate.
    EXPECT_CONTAINS(textsTape.flatten(), "Zoltan the Level 1 Knight"); // The certificate lists the party.
    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_CASTLE_LAMBENT, MAP_HARMONDALE)); // Teleported to Harmondale.
    EXPECT_EQ(posTape.back(), Vec3f(-17331, 12547, 466)); // Respawns at 465, stands at 466 once the game plays again.
    ASSERT_EQ(messageBoxesTape.flatten().size(), 1); // Ending message box was displayed.
    EXPECT_TRUE(messageBoxesTape.flatten().front().starts_with("Congratulations Adventurer"));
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
        test.prepareForNextTest();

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
        test.prepareForNextTest();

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

GAME_TEST(Issues, Issue414) {
    test.playTraceFromTestData("issue_414.mm7", "issue_414.json");
    EXPECT_EQ(pParty->pCharacters[2].mana, 253);
    EXPECT_EQ(pParty->pCharacters[3].mana, 690);
}

GAME_TEST(Issues, Issue416) {
    // Dragons in the narrow part of The Dragon Caves were pushed underground, where they still blocked the way.
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.NoDamage.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_DRAGON_CAVES, Vec3f(-1291, 663, 1), 270); // North of the narrow part, facing it.
    engine->config->debug.NoActors.setValue(false);
    int dragonId = game.spawnMonster(Vec3f(-1300, -700, 0), MONSTER_DRAGON_A)->id; // The passage is some 950 units wide here, and the dragon takes 1300.
    auto zTape = actorTapes.custom(dragonId, [](const Actor &actor) { return actor.pos.z; });
    auto stateTape = actorTapes.aiState(dragonId);
    test.startTaping();
    game.tick(60); // The dragon tries to squeeze through and shoots at the party.
    EXPECT_CONTAINS(stateTape, Pursuing); // It didn't just stand there.
    EXPECT_GT(zTape.min(), -5); // The floor is at 0 here, and a dragon that squeezes through can dip a few units into it.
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
    auto textTape = tapes.allGUIWindowsText();
    auto soundsTape = tapes.sounds();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.tick(); // The party stands in the world.
    game.castQuickSpell(0, SPELL_WATER_LLOYDS_BEACON); // Opens Lloyd's book.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the book.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME));
    EXPECT_CONTAINS(textTape.flatten(), localization->str(LSTR_SET_BEACON)); // The title of Lloyd's book.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_openbook, SOUND_closebook)); // The book opened once.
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
    game.tick(); // The spell is cast in the frame after the spellbook closes.
    EXPECT_LT(actorHpsTape.slice(0).delta(), 0);
    EXPECT_LT(actorHpsTape.slice(1).delta(), 0);
    EXPECT_EQ(actorHpsTape.slice(2).delta(), 0); // Out of sight.
    EXPECT_EQ(experiencesTape.delta(), tape(4, 4, 4, 4)); // 2 for each of the two dead peasants.
    EXPECT_EQ(hpsTape, tape({1, 1, 1, 1}, {45, 39, 35, 22})); // The party drinks the souls and is back at full health.
}
