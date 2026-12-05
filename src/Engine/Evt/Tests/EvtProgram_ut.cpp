#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtProgram.h"

static EvtInstruction makeInstruction(EvtOpcode opcode, int step) {
    EvtInstruction result(opcode);
    result.step = step;
    return result;
}

UNIT_TEST(EvtProgram, Hints) {
    // A MouseOver should become the hint of its event and stay out of its instructions. An event that has a hint and
    // then exits, or has nothing else, should only show the hint.
    EvtProgram program;
    program.add(1, EvtInstruction(EVENT_MouseOver));
    program.add(1, EvtInstruction(EVENT_Exit));
    program.add(2, EvtInstruction(EVENT_MouseOver));
    program.add(2, EvtInstruction(EVENT_OpenChest));
    program.add(3, EvtInstruction(EVENT_MouseOver));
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
    // A LocationName should be dropped, so an event made of a hint, a LocationName and an Exit only shows the hint.
    EvtProgram program;
    program.add(1, EvtInstruction(EVENT_MouseOver));
    program.add(1, EvtInstruction(EVENT_LocationName));
    program.add(1, EvtInstruction(EVENT_Exit));

    ASSERT_EQ(program.function(1).size(), 1);
    EXPECT_EQ(program.function(1)[0].opcode, EVENT_Exit);
    EXPECT_TRUE(program.isHintOnly(1));
}

UNIT_TEST(EvtProgram, StepOrder) {
    // Instructions should be kept in step order, so an event whose Exit at step 0 comes after its step 1 should only
    // show its hint.
    EvtProgram program;
    program.add(1, makeInstruction(EVENT_MouseOver, 1));
    program.add(1, makeInstruction(EVENT_Add, 1));
    program.add(1, makeInstruction(EVENT_Exit, 0));

    ASSERT_EQ(program.function(1).size(), 2);
    EXPECT_EQ(program.function(1)[0].opcode, EVENT_Exit);
    EXPECT_EQ(program.function(1)[1].opcode, EVENT_Add);
    EXPECT_TRUE(program.isHintOnly(1));
    EXPECT_FALSE(program.isInteractive(1));
}

UNIT_TEST(EvtProgram, RepeatedStep) {
    // Instructions that share a step should keep the order they were added in, so a lookup by step finds the first.
    EvtProgram program;
    program.add(1, makeInstruction(EVENT_ChangeDoorState, 0));
    program.add(1, makeInstruction(EVENT_Compare, 0));
    program.add(1, makeInstruction(EVENT_Exit, 1));

    EXPECT_EQ(program.instruction(1, 0).opcode, EVENT_ChangeDoorState);
}

UNIT_TEST(EvtProgram, NoStepZero) {
    // A click starts an event at step 0, so an event with nothing there should neither be interactive nor do more than
    // show its hint.
    EvtProgram program;
    program.add(1, makeInstruction(EVENT_MouseOver, 1));
    program.add(1, makeInstruction(EVENT_Add, 1));

    EXPECT_TRUE(program.isHintOnly(1));
    EXPECT_FALSE(program.isInteractive(1));
}
