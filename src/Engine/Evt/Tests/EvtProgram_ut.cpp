#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtProgram.h"

static EvtInstruction mouseOver(int textId) {
    EvtInstruction result(EVENT_MouseOver);
    result.data.text_id = textId;
    return result;
}

UNIT_TEST(EvtProgram, Hints) {
    // A MouseOver should become the hint of its event and stay out of its instructions. An event that has a hint and
    // then exits, or has nothing else, only shows the hint.
    EvtProgram program;
    program.add(1, mouseOver(3));
    program.add(1, EvtInstruction(EVENT_Exit));
    program.add(2, mouseOver(4));
    program.add(2, EvtInstruction(EVENT_OpenChest));
    program.add(3, mouseOver(5));
    program.add(4, EvtInstruction(EVENT_Exit));

    ASSERT_EQ(program.function(1).size(), 1);
    EXPECT_EQ(program.function(1)[0].opcode, EVENT_Exit);
    EXPECT_TRUE(program.isHintOnly(1));
    EXPECT_FALSE(program.isHintOnly(2)); // Opens a chest too.
    EXPECT_TRUE(program.function(3).empty());
    EXPECT_TRUE(program.isHintOnly(3));
    EXPECT_FALSE(program.isHintOnly(4)); // Has no hint.
}

UNIT_TEST(EvtProgram, LocationName) {
    // A LocationName should be dropped, it's not a command and nothing reads it.
    EvtProgram program;
    program.add(1, mouseOver(3));
    program.add(1, EvtInstruction(EVENT_LocationName));
    program.add(1, EvtInstruction(EVENT_Exit));

    ASSERT_EQ(program.function(1).size(), 1);
    EXPECT_EQ(program.function(1)[0].opcode, EVENT_Exit);
    EXPECT_TRUE(program.isHintOnly(1));
}
