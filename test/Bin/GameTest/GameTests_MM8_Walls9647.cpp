#include <gtest/gtest.h>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/Spells/Spells.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIWindow.h"

// First Aid could not be cast on the fifth party member, the spell-target window had four character buttons and
// no "5" key. Member 1 casts it, and the window is answered with its fifth button, then with the key.
GAME_TEST(MM8, Walls9647_ASpellIsAimedAtTheFifthMember) {
    REQUIRE_MM8();
    for (bool byKey : {false, true}) {
        game.startNewGame();
        game.tick(10);
        if (current_screen_type == SCREEN_NPC_DIALOGUE) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
        ASSERT_TRUE(pParty->recruitRoster(4));
        ASSERT_TRUE(pParty->recruitRoster(34));
        ASSERT_TRUE(pParty->activateFromInn(1));
        ASSERT_TRUE(pParty->recruitRoster(2));
        ASSERT_EQ(pParty->activeCharacterCount(), 5);

        Character &caster = pParty->pCharacters[0];
        caster.classType = CLASS_MM8_CLERIC;
        caster.uLevel = 50;
        caster.bHaveSpell[SPELL_BODY_FIRST_AID] = true;
        caster.pActiveSkills[skillForSpell(SPELL_BODY_FIRST_AID)] = CombinedSkillValue(4, pSpellDatas[SPELL_BODY_FIRST_AID].skillMastery);
        caster.mana = caster.GetMaxMana();
        ASSERT_GT(caster.mana, 10);
        pParty->pCharacters[3].health = 1;
        pParty->pCharacters[4].health = 1;
        auto fourthHpTape = charTapes.hp(3);
        auto fifthHpTape = charTapes.hp(4);
        auto manaTape = charTapes.mp(0);
        test.startTaping();

        game.castSpell(1, SPELL_BODY_FIRST_AID);
        ASSERT_NE(pGUIWindow_CastTargetedSpell, nullptr);
        if (byKey) {
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_5);
        } else {
            game.pressGuiButton("CastSpell_Character5");
        }
        game.tick(2); // the pick closes the window, and the heal lands on the frame after

        test.stopTaping();
        EXPECT_EQ(pGUIWindow_CastTargetedSpell, nullptr);
        EXPECT_EQ(fourthHpTape, tape(1));
        EXPECT_GT(fifthHpTape.delta(), 0);
        EXPECT_LT(manaTape.delta(), 0);
    }
}
