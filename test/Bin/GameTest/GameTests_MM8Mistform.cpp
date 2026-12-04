#include "GameTestCommon.h"

#include "Testing/Game/GameTest.h"

#include "Core/Time/Duration.h"

#include "Engine/GameType.h"
#include "Engine/Components/Control/EngineController.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/ActorEnums.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Party.h"

// The dummy's to-hit roll is a coin flip, so one swing can miss on the base too.
static constexpr int kAttacks = 20;

// A physical monster blow on a Mistform character shows a hit for 0 damage where mm8.exe shows a miss.
GAME_TEST(MM8, Mistform_PhysicalMonsterAttackMissesWhenMistform) {
    REQUIRE_MM8();
    game.startNewGame();
    test.startTaping();
    game.tick(1);

    Character &player = pParty->pCharacters[0];
    player.pCharacterBuffs[CHARACTER_BUFF_MISTFORM].Apply(pParty->GetPlayingTime() + Duration::fromHours(1), MASTERY_NOVICE, 0, 0, 0);
    Actor *monster = game.spawnMonster(pParty->pos + Vec3f(0, 80, 0), MONSTER_RAT_A, SPAWN_DUMMY);
    Pid attacker = Pid::actor(monster->id);

    auto hpTape = charTapes.hp(0);
    for (int i = 0; i < kAttacks; i++)
        DamageCharacterFromMonster(attacker, ABILITY_ATTACK1, 0);
    game.tick(1);

    EXPECT_EQ(hpTape.delta(), 0);
    // A miss reaction sets one of the miss portraits, while a hit for 0 damage leaves the normal one.
    EXPECT_TRUE(player.portrait == PORTRAIT_48 || player.portrait == PORTRAIT_49 || player.portrait == PORTRAIT_50);
}
