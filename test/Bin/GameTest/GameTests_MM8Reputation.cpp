#include "GameTestCommon.h"

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Localization.h"
#include "Engine/Objects/NPCEnums.h"
#include "Engine/Party.h"
#include "Engine/Tables/NPCTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIQuickReference.h"

// Hiring a pirate made the Quick Reference and the %11 dialogue token show the party reputation (8, Unfriendly) instead of
// the location reputation (3, Neutral) that mm8.exe shows.
// TODO(reputation): replay the Quick Reference line and %11 in a scenario once the scenario driver has a reputation fact.
GAME_TEST(MM8, Reputation_DisplayShowsLocationNotParty) {
    REQUIRE_MM8();
    game.startNewGame();

    currentLocationInfo().reputation = 3;

    // Hires the golem as a pirate, a reputation profession that adds 5 to the party value.
    NPCData &golem = pNPCStats->pNPCData[56];
    golem.profession = NPC_PROFESSION_PIRATE;
    golem.flags |= NPC_HIRED;
    pParty->CountHirelings();
    ASSERT_EQ(pParty->GetPartyReputation(), 8);

    EXPECT_EQ(quickReferenceReputationLine(), fmt::format("{}: {::}3 {}\f00000", localization->str(LSTR_REPUTATION), ui_character_default_text_color.tag(), GetReputationString(3)));
    EXPECT_EQ(BuildDialogueString("%11", 0, &golem), GetReputationString(3));
}
