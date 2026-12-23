#include <fmt/format.h>
#include <fmt/ranges.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#include "Testing/Game/GameTest.h"

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/GameType.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Spells/SpellEnums.h"
#include "Engine/Tables/MapTable.h"
#include "Library/Logger/Logger.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/ItemGrid.h"
#include "GUI/UI/UIHouses.h"

#include "Library/Json/Json.h"

// MM8's Dark Grasp sat in the slot of MM7's Sacrifice and was cast as Sacrifice. A Dark Grandmaster casts it at a
// monster that shoots: the monster is held to melee, slowed, its armour and its melee damage halved. The same monster left
// alone keeps shooting.
GAME_TEST(MM8, Walls9611_DarkGraspHoldsAShooterToMelee) {
    REQUIRE_MM8();
    for (bool grasp : {false, true}) {
        game.startNewGame();
        game.tick(5);
        engine->config->debug.NoActors.setValue(false);
        Character &caster = pParty->pCharacters[0];
        caster.pActiveSkills[SKILL_DARK] = CombinedSkillValue(10, MASTERY_GRANDMASTER);
        caster.bHaveSpell[SPELL_DARK_SACRIFICE] = true;
        caster.mana = 1000;
        MonsterId shooterId = MONSTER_INVALID;
        for (MonsterId id : pMonsterStats->infos.indices()) {
            if (pMonsterStats->infos[id].attack1MissileType != MONSTER_PROJECTILE_NONE && pMonsterStats->infos[id].attack1DamageDiceSides > 3) {
                shooterId = id;
                break;
            }
        }
        ASSERT_NE(shooterId, MONSTER_INVALID);
        Actor *shooter = game.spawnMonster(pParty->pos + Vec3f(0, 800, 0), shooterId, SPAWN_STATIONARY);
        const int index = static_cast<int>(pActors.size()) - 1;
        ASSERT_EQ(&pActors[index], shooter);

        // The tapes of the first round still tick in the second one, where the new game has dropped the monster.
        auto buffTape = [&](ActorBuff buff) {
            return tapes.custom([index, buff] { return index < std::ssize(pActors) && pActors[index].buffs[buff].Active(); });
        };
        auto meleeOnlyTape = buffTape(ACTOR_BUFF_MELEE_ONLY);
        auto damageHalvedTape = buffTape(ACTOR_BUFF_DAMAGE_HALVED);
        auto slowedTape = buffTape(ACTOR_BUFF_SLOWED);
        auto armourHalvedTape = buffTape(ACTOR_BUFF_HALVED_ARMOR);
        auto shotsTape = tapes.custom([index] {
            int shots = 0;
            for (const SpriteObject &object : pSpriteObjects)
                shots += object.uObjectDescID != 0 && object.spell_caster_pid == Pid(OBJECT_Actor, index) ? 1 : 0;
            return shots;
        });
        auto manaTape = charTapes.mp(0);
        test.startTaping();

        if (grasp)
            game.castSpell(0, SPELL_DARK_SACRIFICE, shooter);
        game.tick(150); // the shooter draws and looses a few times

        test.stopTaping();
        const MonsterInfo &info = shooter->monsterInfo;
        const int highestRoll = info.attack1DamageDiceRolls * info.attack1DamageDiceSides + info.attack1DamageBonus;
        int highestSeen = 0;
        for (int i = 0; i < 200; i++)
            highestSeen = std::max(highestSeen, shooter->_43B3E0_CalcDamage(ABILITY_ATTACK1));
        MM_INFO("[WALLS9611] Dark Grasp {}: '{}' shots in the air at most {}, highest hit {} of {}, mana {} -> {}", grasp ? "cast" : "not cast",
                pMonsterStats->infos[shooterId].name, shotsTape.max(), highestSeen, highestRoll, manaTape.front(), manaTape.back());
        if (grasp) {
            EXPECT_EQ(meleeOnlyTape, tape(false, true));
            EXPECT_EQ(damageHalvedTape, tape(false, true));
            EXPECT_EQ(slowedTape, tape(false, true));
            EXPECT_EQ(armourHalvedTape, tape(false, true));
            EXPECT_EQ(shotsTape.max(), 0);
            EXPECT_LE(highestSeen, highestRoll / 2);
            EXPECT_LT(manaTape.back(), manaTape.front());
        } else {
            EXPECT_EQ(meleeOnlyTape, tape(false));
            EXPECT_GT(shotsTape.max(), 0);
            EXPECT_GT(highestSeen, highestRoll / 2);
        }
    }
}

// Dark Grasp slows the monster it holds by 4, the power the original writes into the Slowed buff.
GAME_TEST(MM8, Walls9623_DarkGraspSlowsByFour) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    engine->config->debug.NoActors.setValue(false);
    Character &caster = pParty->pCharacters[0];
    caster.pActiveSkills[SKILL_DARK] = CombinedSkillValue(10, MASTERY_GRANDMASTER);
    caster.bHaveSpell[SPELL_DARK_SACRIFICE] = true;
    caster.mana = 1000;
    Actor *monster = game.spawnMonster(pParty->pos + Vec3f(0, 800, 0), MONSTER_RAT_A, SPAWN_DUMMY);
    const int index = static_cast<int>(pActors.size()) - 1;
    ASSERT_EQ(&pActors[index], monster);

    auto slowPowerTape = tapes.custom([index] {
        return index < std::ssize(pActors) ? pActors[index].buffs[ACTOR_BUFF_SLOWED].power : 0;
    });
    test.startTaping();
    game.castSpell(0, SPELL_DARK_SACRIFICE, monster);
    game.tick(1);
    test.stopTaping();
    EXPECT_EQ(slowPowerTape.back(), 4);
}

// the shops refused to mend or buy MM7's "quest artifacts", items 529 and up. MM8's own shops take every artifact and
// relic and refuse from 538 up, so the Mace of the Sun stays broken there too. Alvar, the weapon shop: a broken Blade of Mercy
// (529) and a broken Mace of the Sun (538) in Viaas' pack, and the shop's Repair row.
GAME_TEST(MM8, Walls9611_AShopMendsARelicAndNotTheMaceOfTheSun) {
    REQUIRE_MM8();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    Character &viaas = pParty->pCharacters[0];
    pParty->SetGold(100000);
    ASSERT_EQ(pItemTable->items[ItemId(529)].name, "Blade of Mercy");
    ASSERT_EQ(pItemTable->items[ItemId(538)].name, "Mace of the Sun");
    for (ItemId id : {ItemId(529), ItemId(538)}) {
        Item item;
        item.itemId = id;
        item.flags = ITEM_IDENTIFIED | ITEM_BROKEN;
        ASSERT_TRUE(viaas.inventory.tryAdd(item)) << "no room in the pack for " << pItemTable->items[id].name;
    }

    HouseId polishedSteel = HOUSE_INVALID;
    for (HouseId house : houseTable.indices())
        if (houseTable[house].name == "Polished Steel")
            polishedSteel = house;
    ASSERT_NE(polishedSteel, HOUSE_INVALID);
    game.teleportTo(MAP_MM8_ALVAR, Vec3f(0, 0, 0), 0); // Loads the map to read its doors from.
    int doorEvent = -1;
    for (const EventTrigger &trigger : engine->_localEventMap.enumerateTriggers(EVENT_SpeakInHouse))
        if (!engine->_localEventMap.isHintOnly(trigger.eventId) && engine->_localEventMap.instruction(trigger.eventId, trigger.eventStep).data.house_id == polishedSteel)
            doorEvent = trigger.eventId;
    ASSERT_GE(doorEvent, 0);
    const BLVFace *door = nullptr;
    int doorIndex = -1;
    for (const BLVFace &face : pOutdoor->faces)
        if (face.eventId == doorEvent && face.Clickable() && (!door || std::abs(face.facePlane.normal.z) < std::abs(door->facePlane.normal.z)))
            door = &face, doorIndex = static_cast<int>(&face - pOutdoor->faces.data());
    ASSERT_NE(door, nullptr);
    Vec3f doorCenter((door->boundingBox.x1 + door->boundingBox.x2) / 2, (door->boundingBox.y1 + door->boundingBox.y2) / 2,
                     door->boundingBox.z1);
    Vec3f front = doorCenter + door->facePlane.normal * 250.0f;
    int yaw = static_cast<int>(std::lround(std::atan2(-door->facePlane.normal.y, -door->facePlane.normal.x) * 180.0f / M_PI));

    auto houseTape = tapes.house();
    test.startTaping();
    game.teleportTo(MAP_MM8_ALVAR, Vec3f(front.x, front.y, doorCenter.z), (yaw + 360) % 360); // In front of Polished Steel.
    game.tick(1);
    game.pointMouseAtFace(doorIndex);
    game.tick(1);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(5);
    ASSERT_EQ(houseTape.back(), polishedSteel);
    ASSERT_TRUE(window_SpeakInHouse);
    for (const char *option : {"HouseDialogue_Option2", "HouseDialogue_Option2"}) { // Display Equipment, then Repair.
        game.hoverGuiButton(option);
        game.tick(1);
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick(2);
    }
    ASSERT_EQ(window_SpeakInHouse->currentDialogue(), DIALOGUE_SHOP_REPAIR);

    // A click on a pack item in the Repair row mends it.
    for (ItemId id : {ItemId(529), ItemId(538)}) {
        for (InventoryEntry entry : viaas.inventory.entries()) {
            if (entry->itemId != id || !entry->IsBroken())
                continue;
            Recti geometry = entry.geometry();
            Pointi center = mapFromInventoryGrid(geometry.topLeft(), Pointi(14, 17)) + Pointi(geometry.w * 32 / 2, geometry.h * 32 / 2);
            game.pressAndReleaseButton(BUTTON_LEFT, center.x, center.y);
            game.tick(5);
            break;
        }
    }

    std::string broken;
    for (InventoryEntry entry : viaas.inventory.entries())
        if (entry->IsBroken() && (entry->itemId == ItemId(529) || entry->itemId == ItemId(538)))
            broken += fmt::format(" '{}'", pItemTable->items[entry->itemId].name);
    EXPECT_EQ(broken, " 'Mace of the Sun'");
}
