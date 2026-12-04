#include <fmt/format.h>
#include <gtest/gtest.h>

#include <string>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Objects/Item.h"
#include "Engine/Party.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIWindow.h"

// a Grandmaster Water caster who picks a town in the Town Portal book arrives at that town. The book listed MM7's
// towns on MM8, so the first marker took an MM8 party to a map that MM8 does not have.
GAME_TEST(MM8, Walls9625_BGrandmasterTownPortalArrivesAtAlvar) {
    REQUIRE_MM8();
    auto mapTape = tapes.map();
    game.startNewGame();
    test.startTaping();

    // The Alvar fountain registers the town for Town Portal; the test sets that bit instead of walking to the fountain.
    pParty->_questBits[static_cast<QuestBit>(181)] = true;
    pParty->pCharacters[0].pActiveSkills[SKILL_WATER] = CombinedSkillValue(10, MASTERY_GRANDMASTER);
    pParty->pCharacters[0].bHaveSpell[SPELL_WATER_TOWN_PORTAL] = true;
    pParty->pCharacters[0].mana = 100;

    game.castSpell(1, SPELL_WATER_TOWN_PORTAL); // 1-based: pCharacters[0].
    game.tick(2);
    game.pressGuiButton("TownPortalBook_Marker0"); // Alvar.
    game.tick();
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_MM8_DAGGER_WOUND_ISLAND, MAP_MM8_ALVAR));
    EXPECT_EQ(pParty->pos, Vec3f(-8, 15447, 448));
}
