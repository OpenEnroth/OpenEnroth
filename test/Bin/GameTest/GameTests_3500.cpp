#include <algorithm>
#include <array>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Engine/Localization.h"
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/SpriteObject.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouses.h"

#include "Library/Platform/Interface/PlatformEnumFunctions.h"

static void takeFromOpenChest(EngineController &game, ItemId item, int characterIndex) {
    game.pointMouseAtInventoryItem(item);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    game.pressAndReleaseKey(platformKeyForDigit(characterIndex + 1)); // The digit key drops the item from the cursor into the character's backpack.
    game.tick();
    ASSERT_TRUE(pParty->pCharacters[characterIndex].inventory.find(item));
}

static void pickUpFloorItem(EngineController &game, ItemId item) {
    auto sprite = std::ranges::find_if(pSpriteObjects, [item](const SpriteObject &sprite) { return sprite.uObjectDescID != 0 && sprite.containing_item.itemId == item; });
    ASSERT_NE(sprite, pSpriteObjects.end());
    game.pointMouseAtSprite(sprite - pSpriteObjects.begin());
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    ASSERT_TRUE(pParty->hasItem(item));
}

static void talkToNpc(EngineController &game, int npcId) {
    auto actor = std::ranges::find(pActors, npcId, &Actor::npcId);
    ASSERT_NE(actor, pActors.end());
    game.pointMouseAtActor(actor->id);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
}

static void talkInHouse(EngineController &game, std::initializer_list<std::string_view> labels) {
    // Enters the house the party faces, presses the dialogue buttons with these labels in order, and leaves.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    for (std::string_view label : labels) {
        game.pressGuiButtonWithLabel(label);
        game.tick();
    }
    game.goToGame();
}

static void useMapExit(EngineController &game) {
    // Uses the exit the party faces and confirms the travel.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Transition_Yes");
    game.skipLoadingScreen();
}

static void walkThroughExit(EngineController &game) {
    // Takes a step through the map edge or onto the teleporter right in front of the party, and confirms the travel.
    game.pressKey(PlatformKey::KEY_UP);
    game.tick();
    game.releaseKey(PlatformKey::KEY_UP);
    game.pressGuiButton("Transition_Yes");
    game.skipLoadingScreen();
}

static void enterTemple(EngineController &game, std::string_view temple) {
    // Enters the temple's building the party faces, and goes on into the temple's dungeon. The game lists the dungeon's
    // entrance among the people in the building, under the temple's name.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButtonWithLabel(fmt::format("Converse with {}", temple));
    game.tick();
    game.pressGuiButtonWithLabel(fmt::format("Enter {}", temple));
    game.skipLoadingScreen();
}

static void takeLightAltarPiece(EngineController &game) {
    // Takes the Light half of the altar key from its chest in the Temple of Light.
    ASSERT_EQ(pParty->activeCharacterIndex(), 1); // The thief disarms the chest's trap.
    game.teleportTo(MAP_TEMPLE_OF_THE_LIGHT, Vec3f(-150, 17888, -319), 180); // In front of the chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    takeFromOpenChest(game, ITEM_QUEST_ALTAR_PIECE_LIGHT, 1);
    game.goToGame();
}

static void takeDarkAltarPiece(EngineController &game) {
    // Takes the Dark half of the altar key from its chest in the Temple of Dark. The chest is under the altar, and
    // Space reaches neither of them, so both take a click.
    ASSERT_EQ(pParty->activeCharacterIndex(), 1); // The thief disarms the chest's trap.
    game.teleportTo(MAP_TEMPLE_OF_THE_DARK, Vec3f(0, 2998, 129), 270, -30); // North of the altar.
    game.pointMouseAtFace(3558); // The altar.
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(10); // The altar slides far enough off the chest to click it.
    game.pointMouseAtFace(3552); // The chest.
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    takeFromOpenChest(game, ITEM_QUEST_ALTAR_PIECE_DARK, 1);
    game.goToGame();
}

static void takeControlCube(EngineController &game, int actorId, Vec3f nextToBody) {
    // Kills the owner of the control cube, Tolberti or Robert the Wise, in his house and searches the body. The two
    // houses are one map.
    Actor::Die(actorId);
    game.tick(10); // The owner falls dead.
    game.teleportTo(MAP_SMALL_HOUSE, nextToBody, 270, -15);
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_TRUE(pParty->hasItem(ITEM_QUEST_CONTROL_CUBE));
}

static void fetchSoulJars(EngineController &game) {
    // Takes the case of soul jars from its chest in Thunderfist Mountain.
    game.teleportTo(MAP_MOUNT_NIGHON, Vec3f(-7616, -7850, 3201), 270); // In front of Thunderfist Mountain.
    useMapExit(game);
    game.teleportTo(MAP_THUNDERFIST_MOUNTAIN, Vec3f(240, -9466, 1985), 90); // In front of the soul jars' chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    takeFromOpenChest(game, ITEM_QUEST_CASE_OF_SOUL_JARS, 1);
    game.goToGame();
}

static void killXenofex(EngineController &game) {
    // Kills Xenofex in Colony Zod and leaves the map, which is when the game marks Xenofex dead.
    game.teleportTo(MAP_LAND_OF_THE_GIANTS, Vec3f(-18369, -11921, 3226), 180); // In front of Colony Zod.
    game.goToGame(); // Closes Archibald's greeting.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Puts Archibald's gift, a Blaster, from the cursor into a backpack.
    game.tick();
    useMapExit(game);
    Actor::Die(0); // Xenofex.
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(2486, -1356, 1), 0); // In front of Colony Zod's exit.
    useMapExit(game);
}

static void learnDisarmTrap(EngineController &game) {
    // Trains the thief to level 12 in the training hall the party faces, puts the skill points into Disarm Trap and
    // buys Expert in Tularean Forest and Master in Harmondale.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // The thief.
    game.tick();
    for (int level = 2; level <= 12; level++) {
        game.pressGuiButtonWithLabel("Train to level");
        game.tick(2); // The hall closes the training dialogue and opens its menu again on the next frame.
    }
    game.goToInventory(1);
    game.pressAndReleaseKey(PlatformKey::KEY_S);
    game.tick();
    for (int level = 2; level <= 10; level++) {
        game.pressGuiButton(fmt::format("CharacterSkills_Skill{}", std::to_underlying(SKILL_TRAP_DISARM)));
        game.tick();
    }
    game.goToGame();
    game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(-15510, -7914, 1345), 135); // In front of Gretchin Fiddlebone's house.
    talkInHouse(game, {"Converse with Gretchin Fiddlebone", "Disarm Trap Expert", "Become Expert in Disarm Trap"});
    game.teleportTo(MAP_HARMONDALE, Vec3f(-18066, 3552, 2625), 180); // In front of Lenord Skinner's house.
    talkInHouse(game, {"Converse with Lenord Skinner", "Disarm Trap Master", "Become Master in Disarm Trap"});
}

// 3500

GAME_TEST(Issues, Issue3501) {
    // It should be possible to finish the main quest from a new game on both the Light and the Dark path.
    for (bool light : {true, false}) {
        test.prepareForNextTest();
        SCOPED_TRACE(light ? "Light path" : "Dark path");
        std::vector<QuestBit> milestones = {QBIT_HARMONDALE_REBUILT, light ? QBIT_LIGHT_PATH : QBIT_DARK_PATH, QBIT_XENOFEX_KILLED,
                                            QBIT_OSCILLATION_OVERTHRUSTER_TAKEN};
        if (light) {
            milestones.insert(milestones.end(), {QBIT_WALLS_OF_MIST_PASSED, QBIT_ALTAR_PIECES_LIGHT_FINISHED, QBIT_WINE_CELLAR_FINISHED,
                                                 QBIT_SOUL_JARS_LIGHT_FINISHED, QBIT_TOLBERTI_ASSASSINATED});
        } else {
            milestones.insert(milestones.end(), {QBIT_BREEDING_ZONE_FINISHED, QBIT_ALTAR_PIECES_DARK_FINISHED, QBIT_SOUL_JARS_DARK_FINISHED,
                                                 QBIT_CLANKERS_LAB_FINISHED, QBIT_ROBERT_THE_WISE_ASSASSINATED});
        }
        std::vector<TestTape<bool>> bitTapes;
        for (QuestBit bit : milestones)
            bitTapes.push_back(tapes.questBit(bit));
        auto otherPathTape = tapes.questBit(light ? QBIT_DARK_PATH : QBIT_LIGHT_PATH);
        auto wetsuitsTape = tapes.custom([] { return static_cast<int>(std::ranges::count_if(pParty->pCharacters, &Character::hasUnderwaterSuitEquipped)); });
        auto overthrusterTape = tapes.hasItem(ITEM_QUEST_OSCILLATION_OVERTHRUSTER);
        auto moviesTape = tapes.movies();
        auto screenTape = tapes.screen();
        auto messageBoxesTape = tapes.messageBoxes();
        auto mapTape = tapes.map();
        game.startNewGame();
        test.startTaping();

        auto goToThroneRoomDoor = [&] {
            if (light) {
                game.teleportTo(MAP_CELESTE, Vec3f(-1088, 19626, 225), 90); // In front of Castle Lambent.
                useMapExit(game);
                game.teleportTo(MAP_CASTLE_LAMBENT, Vec3f(-3584, 12714, 1121), 90); // In front of the throne room.
            } else {
                game.teleportTo(MAP_PIT, Vec3f(-11226, -20284, 1), 180); // In front of Castle Gloaming.
                useMapExit(game);
                game.teleportTo(MAP_CASTLE_GLOAMING, Vec3f(-10314, -18560, -2855), 180); // In front of the throne room.
            }
        };

        // Margaret, the party's guide on Emerald Island, would stop the party with a talk at every sight.
        game.pressGuiButton("Game_Hireling1");
        game.tick();
        game.pressGuiButtonWithLabel("Tour Off");
        game.tick();
        game.goToGame();

        // Emerald Island crates: a potion bottle and berries for the red potion, and the seashell.
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(-696, 16800, 96), 90); // In front of the first crate.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        takeFromOpenChest(game, ITEM_POTION_BOTTLE, 0);
        takeFromOpenChest(game, ITEM_REAGENT_WIDOWSWEEP_BERRIES, 0);
        game.goToGame();
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(-568, 16560, 96), 90); // In front of the second crate.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        takeFromOpenChest(game, ITEM_QUEST_SEASHELL, 0);
        game.goToGame();
        game.goToInventory(0);
        game.pointMouseAtInventoryItem(ITEM_REAGENT_WIDOWSWEEP_BERRIES);
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick();
        game.pointMouseAtInventoryItem(ITEM_POTION_BOTTLE);
        game.pressButton(BUTTON_RIGHT); // Right-click actions run while the button is held.
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.tick();
        game.goToGame();

        // Temple of the Moon: the floor tile and the wealthy hat.
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(15810, 12168, 1203), 0); // In front of the Temple of the Moon.
        useMapExit(game);
        game.teleportTo(MAP_TEMPLE_OF_THE_MOON, Vec3f(-4020, 6336, -96), 180, -30);
        pickUpFloorItem(game, ITEM_QUEST_FLOOR_TILE_W_MOON_INSIGNIA);
        game.teleportTo(MAP_TEMPLE_OF_THE_MOON, Vec3f(-6058, 6784, -96), 180); // In front of the chest.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        takeFromOpenChest(game, ITEM_QUEST_WEALTHY_HAT, 0);
        game.goToGame();

        // Dragon's Lair: the longbow, and a missing contestant's shield that Lord Markham pays for.
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(14010, 16384, 169), 180); // In front of the Dragon's Lair.
        useMapExit(game);
        game.teleportTo(MAP_DRAGONS_LAIR, Vec3f(0, 2780, 1), 90, -30);
        pickUpFloorItem(game, ITEM_LONGBOW);
        game.teleportTo(MAP_DRAGONS_LAIR, Vec3f(0, 2480, 1), 270, -30);
        pickUpFloorItem(game, ITEM_QUEST_CONTESTANTS_SHIELD);
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(16154, 8560, 128), 180); // In front of Lord Markham's manor.
        talkInHouse(game, {"Converse with Lord Markham", "Missing Contestants", "Missing Contestants"});

        // Ailyssa the Bard sells her lute.
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(11700, 4672, 96), 0);
        talkToNpc(game, 4);
        game.pressGuiButtonWithLabel("Lute");
        game.tick();
        game.pressGuiButtonWithLabel("Buy Lute");
        game.tick();
        game.goToGame();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Puts the lute from the cursor into a backpack.
        game.tick();

        // The judge takes one item per question, and the seventh question declares the winner.
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(16154, 8560, 128), 180); // In front of Lord Markham's manor.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButtonWithLabel("Converse with Thomas the Judge");
        game.tick();
        for (int question = 0; question < 7; question++) {
            game.pressGuiButtonWithLabel("What do you have?");
            game.tick();
        }
        game.goToGame();
        talkInHouse(game, {"Congratulations", "Your ship"});
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(11008, 34, 192), 90); // In front of the ship.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButtonWithLabel("Cast off!");
        game.skipLoadingScreen();

        // In Harmondale, the butler meets the new lords at the castle door and asks them to clean the castle out. The
        // dwarves' throne room stays locked until they have.
        game.teleportTo(MAP_HARMONDALE, Vec3f(-18118, 12544, 480), 180); // In front of Castle Harmondale.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.goToGame(); // Closes the butler's greeting.
        useMapExit(game);
        for (const Actor &actor : pActors)
            if (actor.group == 5) // The rats, goblins and bats that have to be dead when the party leaves.
                Actor::Die(actor.id);
        game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-5120, -2630, 0), 270); // In front of the castle's exit.
        useMapExit(game);
        game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House.
        talkInHouse(game, {"Converse with Butler", "Goblins"});

        // Hothfarr IX gives an elixir that wakes the dwarves turned to stone in the Red Dwarf Mines.
        game.teleportTo(MAP_BARROW_DOWNS, Vec3f(-2630, 3072, 2080), 180); // In front of Stone City.
        useMapExit(game);
        game.teleportTo(MAP_STONE_CITY, Vec3f(4486, 384, 59), 0); // In front of Hothfarr IX's throne room.
        talkInHouse(game, {"Rescue Dwarves"});
        game.teleportTo(MAP_BRACADA_DESERT, Vec3f(20976, 14590, 0), 90); // In front of the Red Dwarf Mines.
        useMapExit(game);
        for (Vec3f statue : {Vec3f(416, 11360, 0), Vec3f(11136, 6400, -256), Vec3f(8704, 13824, 0), Vec3f(4892, 8968, -128),
                             Vec3f(-3408, 9816, -128), Vec3f(1280, 3072, -128), Vec3f(-3784, 5280, -128)}) {
            game.teleportTo(MAP_RED_DWARF_MINES, statue + Vec3f(250, 0, 0), 180);
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            game.goToGame();
        }
        game.teleportTo(MAP_STONE_CITY, Vec3f(4486, 384, 59), 0); // In front of Hothfarr IX's throne room.
        talkInHouse(game, {"Rescue Dwarves"});

        // Harmondale's first load after the rebuild starts a clock, and 112 days later a messenger brings the news that
        // Judge Grey, the arbiter, is dead. The party waits in the tavern, and is back outside at dawn after every
        // rented night. The clock starts later in the day than that, so the wait takes 113 nights.
        game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House.
        for (int night = 0; night < 113; night++) {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            game.pressGuiButtonWithLabel("Converse with Corbie");
            game.tick();
            game.pressGuiButtonWithLabel("Rent Room");
            game.tick(50); // The party sleeps.
            ASSERT_EQ(current_screen_type, SCREEN_GAME);
        }
        game.teleportTo(MAP_HARMONDALE, Vec3f(-18118, 12544, 480), 180); // In front of Castle Harmondale.
        useMapExit(game);
        game.teleportTo(MAP_CASTLE_HARMONDALE, Vec3f(-5120, -2630, 0), 270); // In front of the castle's exit.
        useMapExit(game); // The messenger meets the party on the way out.
        game.goToGame();

        // The judge that the party picks as the new arbiter decides which side the party is on.
        if (light) {
            game.teleportTo(MAP_BRACADA_DESERT, Vec3f(-13206, 18496, 801), 0); // In front of Familiar Place.
            talkInHouse(game, {"Converse with Judge Fairweather", "I choose you!"});
        } else {
            game.teleportTo(MAP_DEYJA, Vec3f(4544, -12378, 2593), 90); // In front of the Snobbish Goblin.
            talkInHouse(game, {"Converse with Judge Sleen", "I choose you!"});
        }
        game.teleportTo(MAP_HARMONDALE, Vec3f(20992, -6486, 673), 90); // In front of the arbiter's house.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // The arbiter rules for the side of the party's judge.
        game.tick();
        game.goToGame();

        // Celeste and the Pit are both open to a party that has chosen a side.
        game.teleportTo(MAP_BRACADA_DESERT, Vec3f(-9728, 10075, 2472), 90); // In front of the teleporter to Celeste.
        walkThroughExit(game);
        game.teleportTo(MAP_HALL_OF_THE_PIT, Vec3f(512, 16106, 161), 90); // In front of the way down to the Pit.
        useMapExit(game);

        if (light) {
            // Gavin Magnus tests the new allies in the Walls of Mist. They have to leave through the back door
            // without killing anything.
            goToThroneRoomDoor();
            talkInHouse(game, {"Proving Grounds"});
            game.teleportTo(MAP_CELESTE, Vec3f(1642, 3712, 97), 0); // In front of the Walls of Mist.
            useMapExit(game);
            game.teleportTo(MAP_WALLS_OF_MIST, Vec3f(-1536, 6154, 1), 90); // In front of the back door.
            useMapExit(game);

            // Passing the test makes the Light Guild's four advisors move to Celeste. Resurectra, Crag Hack and Sir
            // Caneghem give their tasks now, Robert the Wise once theirs are done.
            goToThroneRoomDoor();
            talkInHouse(game, {"Proving Grounds"});
            std::array advisors = {std::tuple(Vec3f(5910, 11584, 1), 180, "Temple of the Dark"), std::tuple(Vec3f(6538, 11456, 33), 0, "Vampires"),
                                   std::tuple(Vec3f(6538, 12544, 33), 0, "Soul Jars")};
            for (auto [door, yaw, topic] : advisors) {
                game.teleportTo(MAP_CELESTE, door, yaw);
                talkInHouse(game, {topic});
            }

            // The altar pieces lie in trapped chests that kill a low level party, so the thief learns to disarm them.
            game.teleportTo(MAP_CELESTE, Vec3f(-2422, 3408, 1), 0); // In front of the training hall.
            learnDisarmTrap(game);

            // Resurectra wants both halves of the altar key, one from each faction's temple.
            game.teleportTo(MAP_CELESTE, Vec3f(-5840, 15030, 225), 90); // In front of the Temple of Light.
            enterTemple(game, "Temple of Light");
            takeLightAltarPiece(game);
            game.teleportTo(MAP_PIT, Vec3f(-16256, -4182, -95), 90); // In front of the Temple of Dark.
            enterTemple(game, "Temple of Dark");
            takeDarkAltarPiece(game);

            // Crag Hack's task counts as done once the party leaves the Wine Cellar, even if the vampires are alive.
            game.teleportTo(MAP_TATALIA, Vec3f(8310, -10608, 289), 180); // In front of the Wine Cellar.
            useMapExit(game);
            game.teleportTo(MAP_WINE_CELLAR, Vec3f(490, -512, 1), 0); // In front of the exit.
            useMapExit(game);

            // Sir Caneghem's soul jars are in Thunderfist Mountain.
            fetchSoulJars(game);

            // The three advisors hear that their tasks are done, and Robert the Wise sends the party after Tolberti's
            // control cube.
            for (auto [door, yaw, topic] : advisors) {
                game.teleportTo(MAP_CELESTE, door, yaw);
                talkInHouse(game, {topic});
            }
            game.teleportTo(MAP_CELESTE, Vec3f(5750, 12416, 33), 180); // In front of Robert the Wise's house.
            talkInHouse(game, {"Tolberti"});
            game.teleportTo(MAP_PIT, Vec3f(-7658, -6672, 65), 180); // In front of Tolberti's house.
            useMapExit(game);
            takeControlCube(game, 1, Vec3f(-15616, 812, 1)); // The body of Tolberti.
            game.teleportTo(MAP_CELESTE, Vec3f(5750, 12416, 33), 180); // In front of Robert the Wise's house.
            talkInHouse(game, {"Tolberti"});

            // With the cube delivered, Resurectra waits in the throne room and wants Xenofex dead.
            goToThroneRoomDoor();
            talkInHouse(game, {"Converse with Resurectra", "Strike the Devils"});
            killXenofex(game);
            goToThroneRoomDoor();
            talkInHouse(game, {"Converse with Resurectra", "Strike the Devils"});
        } else {
            // Archibald sends the new allies through the Breeding Zone under the Pit. His throne room opens in the
            // evening, and the guests of the Pit's tavern sleep until then.
            game.teleportTo(MAP_PIT, Vec3f(-1824, -5048, 65), 270); // In front of the Vampyre Lounge.
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            game.pressGuiButtonWithLabel("Rent Room");
            game.tick(70); // The party sleeps.
            ASSERT_EQ(current_screen_type, SCREEN_GAME);
            goToThroneRoomDoor();
            talkInHouse(game, {"Breeding Pit"});
            game.teleportTo(MAP_PIT, Vec3f(-5376, 394, -415), 90); // In front of the Breeding Zone.
            useMapExit(game);
            game.teleportTo(MAP_BREEDING_ZONE, Vec3f(-3776, 9898, -2111), 90); // In front of the far exit.
            useMapExit(game);

            // Coming back makes the Dark Guild's four advisors move into the Pit. Kastore, Maximus and Dark Shade give
            // their tasks now, Tolberti once theirs are done.
            goToThroneRoomDoor();
            talkInHouse(game, {"Breeding Pit"});
            std::array advisors = {std::tuple(Vec3f(-6294, -6736, 65), 0, "Temple of the Light"), std::tuple(Vec3f(-6294, -7952, 65), 0, "Soul Jars"),
                                   std::tuple(Vec3f(-7658, -7952, 65), 180, "Clanker's Laboratory")};
            for (auto [door, yaw, topic] : advisors) {
                game.teleportTo(MAP_PIT, door, yaw);
                talkInHouse(game, {topic});
            }

            // The altar pieces lie in trapped chests that kill a low level party, so the thief learns to disarm them.
            game.teleportTo(MAP_PIT, Vec3f(-1792, -11242, 65), 270); // In front of the training hall.
            learnDisarmTrap(game); // The Pit's hall ends its training in the evening, so the throne room is open afterwards.

            // Kastore wants both halves of the altar key, one from each faction's temple.
            game.teleportTo(MAP_PIT, Vec3f(-16256, -4182, -95), 90); // In front of the Temple of Dark.
            enterTemple(game, "Temple of Dark");
            takeDarkAltarPiece(game);
            game.teleportTo(MAP_CELESTE, Vec3f(-5840, 15030, 225), 90); // In front of the Temple of Light.
            enterTemple(game, "Temple of Light");
            takeLightAltarPiece(game);

            // Maximus wants the soul jars from Thunderfist Mountain.
            fetchSoulJars(game);

            // Dark Shade wants the defenses of Clanker's Laboratory switched off.
            game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(14560, 12896, 160), 0); // In front of Clanker's Laboratory.
            useMapExit(game);
            game.teleportTo(MAP_CLANKERS_LABORATORY, Vec3f(2752, 778, 193), 90, -30); // In front of the defenses' switch.
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();

            // The three advisors hear that their tasks are done, and Tolberti sends the party after Robert the Wise's
            // control cube.
            for (auto [door, yaw, topic] : advisors) {
                game.teleportTo(MAP_PIT, door, yaw);
                talkInHouse(game, {topic});
            }
            game.teleportTo(MAP_PIT, Vec3f(-7658, -6672, 65), 180); // In front of Tolberti's house.
            talkInHouse(game, {"Robert the Wise"});
            game.teleportTo(MAP_CELESTE, Vec3f(5750, 12416, 33), 180); // In front of Robert the Wise's house.
            useMapExit(game);
            takeControlCube(game, 0, Vec3f(0, 940, 1)); // The body of Robert the Wise.
            game.teleportTo(MAP_PIT, Vec3f(-7658, -6672, 65), 180); // In front of Tolberti's house.
            talkInHouse(game, {"Robert the Wise"});

            // With the cube delivered, Kastore waits in the castle's throne room and wants Xenofex dead.
            goToThroneRoomDoor();
            talkInHouse(game, {"Strike the Devils"});
            killXenofex(game);
            goToThroneRoomDoor();
            talkInHouse(game, {"Strike the Devils"});
        }

        // The last task is to bring the Oscillation Overthruster from the Lincoln, which lies in the sea west of Avlee.
        // Two chests in the castle hold two wetsuits each, and every character takes one and puts it on.
        if (light) {
            talkInHouse(game, {"Converse with Resurectra", "Final Task"});
        } else {
            talkInHouse(game, {"Final Task"});
        }
        MapId castle = light ? MAP_CASTLE_LAMBENT : MAP_CASTLE_GLOAMING;
        auto wetsuitChests = light ? std::array{std::pair(Vec3f(-2938, 12704, 1057), 180), std::pair(Vec3f(-3974, 12704, 1057), 0)}
                                   : std::array{std::pair(Vec3f(-13846, -1408, -1991), 180), std::pair(Vec3f(-9560, -18790, -2855), 270)};
        for (int chest = 0; chest < 2; chest++) {
            game.teleportTo(castle, wetsuitChests[chest].first, wetsuitChests[chest].second); // In front of a wetsuit chest.
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            takeFromOpenChest(game, ITEM_QUEST_WETSUIT, 2 * chest);
            takeFromOpenChest(game, ITEM_QUEST_WETSUIT, 2 * chest + 1);
            game.goToGame();
        }
        for (int i = 0; i < 4; i++) {
            game.goToInventory(i);
            game.pointMouseAtInventoryItem(ITEM_QUEST_WETSUIT);
            game.pressAndReleaseButton(BUTTON_LEFT);
            game.tick();
            game.pressGuiButton("CharacterScreen_Doll");
            game.tick();
        }
        game.goToGame();

        // The Shoals are past Avlee's west edge, and only a party in wetsuits can walk there.
        game.teleportTo(MAP_AVLEE, Vec3f(-22500, 0, 0), 180); // Next to the west edge.
        walkThroughExit(game);
        game.teleportTo(MAP_SHOALS, Vec3f(-6850, 7920, 288), 180); // In front of the Lincoln's hatch.
        useMapExit(game);

        // The Overthruster's pedestal does nothing until the power is back on.
        game.teleportTo(MAP_LINCOLN, Vec3f(3923, -1302, 1116), 90, -30); // In front of the power console.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.teleportTo(MAP_LINCOLN, Vec3f(4356, -9494, 1549), 90, -30); // In front of the pedestal.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // The Overthruster goes to the cursor.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Into the first character's backpack.
        game.tick();
        game.teleportTo(MAP_LINCOLN, Vec3f(560, 1386, 225), 90); // In front of the hatch, which only opens for a party in wetsuits.
        useMapExit(game);
        game.teleportTo(MAP_SHOALS, Vec3f(22500, -16448, 2405), 0); // Next to the east edge, the only way out of the Shoals.
        walkThroughExit(game);

        // Handing the Overthruster over ends the game, and the ending's movie gives way to the winner's certificate.
        goToThroneRoomDoor();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        if (light) {
            game.pressGuiButtonWithLabel("Converse with Resurectra");
            game.tick();
        }
        game.pressGuiButtonWithLabel("Final Task");
        game.tick(2); // The ending plays, and the certificate opens on the next frame.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Shows the closing message over the certificate.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the certificate, the game goes on in Harmondale.
        game.skipLoadingScreen();

        for (size_t i = 0; i < milestones.size(); i++)
            EXPECT_EQ(bitTapes[i], tape(false, true)) << "Quest bit " << std::to_underlying(milestones[i]); // Every step of the story was completed, and none was undone.
        EXPECT_EQ(otherPathTape, tape(false)); // The party never joined the other side.
        EXPECT_EQ(wetsuitsTape, tape(0, 1, 2, 3, 4)); // The characters put the wetsuits on one by one.
        EXPECT_EQ(overthrusterTape, tape(false, true, false)); // The party found the Overthruster and handed it over.
        auto storyMovies = moviesTape.flatten().filter([](const std::string &movie) {
            return !std::ranges::contains(pAnimatedRooms, movie, &HouseAnimDescr::video_name); // The animations behind houses and dungeon doors.
        });
        // The movies play when the party sails off to Harmondale, when the arbiter rules, on the way out of Colony Zod
        // with Xenofex dead, when the party reports that, and at the end of the game.
        if (light) {
            EXPECT_EQ(storyMovies, tape("pcout01", "arbiter good", "family reunion", "mm3 people good", "Endgame 1 Good")); // The party saw the Light ending.
        } else {
            EXPECT_EQ(storyMovies, tape("pcout01", "arbiter evil", "family reunion", "mm3 people evil", "Endgame 2 Evil")); // The party saw the Dark ending.
        }
        EXPECT_CONTAINS(screenTape, SCREEN_GAMEOVER_WINDOW); // The winner's certificate was shown.
        EXPECT_CONTAINS(messageBoxesTape.flatten(), [](std::string_view text) { return text.starts_with(localization->str(LSTR_CONGRATULATIONS_ADVENTURER)); }); // The closing message was shown.
        EXPECT_EQ(mapTape.back(), MAP_HARMONDALE); // The game went on in Harmondale.
    }
}
