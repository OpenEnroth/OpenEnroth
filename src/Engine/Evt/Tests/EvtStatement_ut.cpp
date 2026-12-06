#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtStatement.h"

static EvtInstruction instruction(EvtOpcode opcode, int step, int target = 0) {
    EvtInstruction result(opcode);
    result.step = step;
    result.target_step = target;
    return result;
}

static EvtStatement call(int instruction) {
    return {EvtCall{instruction}};
}

static EvtStatement branch(int condition, bool isNegated, std::vector<EvtStatement> then, std::vector<EvtStatement> otherwise = {}) {
    return {EvtIf{condition, isNegated, std::move(then), std::move(otherwise)}};
}

static EvtStatement label(int instruction) {
    return {EvtLabel{instruction}};
}

static EvtStatement go(int instruction) {
    return {EvtGoto{instruction}};
}

static bool runs(const std::vector<EvtInstruction> &event, const std::vector<EvtStatement> &statements) {
    return runsLikeEvent(statements, event, 0, EVT_RUN_EVENT);
}

UNIT_TEST(EvtStatement, RunsLikeEvent) {
    // Statements should run like an event only if they run its instructions in its order, whichever way its condition
    // goes.
    std::vector<EvtInstruction> event = {
        instruction(EVENT_Compare, 0, 2),
        instruction(EVENT_Add, 1),
        instruction(EVENT_Subtract, 2),
    };

    EXPECT_TRUE(runs(event, {branch(0, true, {call(1)}), call(2)}));
    EXPECT_TRUE(runs(event, {branch(0, false, {}, {call(1)}), call(2)}));
    EXPECT_FALSE(runs(event, {branch(0, false, {call(1)}), call(2)})); // The wrong way around.
    EXPECT_FALSE(runs(event, {branch(0, true, {}), call(2)})); // A call is missing.
    EXPECT_FALSE(runs(event, {branch(0, true, {call(1)}), call(2), call(2)})); // A call too many.
    EXPECT_FALSE(runs(event, {call(2), branch(0, true, {call(1)})})); // The wrong order.
    EXPECT_FALSE(runs(event, {branch(0, true, {call(1)})})); // Ends too early.
}

UNIT_TEST(EvtStatement, RunsLikeEventWithGotos) {
    // Statements should run like an event only if every goto leads to a label that Lua lets it see, and no label
    // repeats.
    std::vector<EvtInstruction> event = {
        instruction(EVENT_Compare, 0, 3),
        instruction(EVENT_Add, 1),
        instruction(EVENT_Jmp, 2, 4),
        instruction(EVENT_Subtract, 3),
        instruction(EVENT_Set, 4),
    };

    EXPECT_TRUE(runs(event, {branch(0, false, {call(3)}, {call(1), go(4)}), label(4), call(4)}));
    EXPECT_FALSE(runs(event, {branch(0, false, {call(3)}, {call(1), go(3)}), label(4), call(4)})); // No such label.
    EXPECT_FALSE(runs(event, {branch(0, false, {call(3), label(4)}, {call(1), go(4)}), call(4)})); // The label is inside the other branch.
    EXPECT_FALSE(runs(event, {branch(0, false, {call(3)}, {call(1), go(4)}), label(4), label(4), call(4)})); // The label is there twice.

    // A loop that never runs an instruction is the same on both sides.
    std::vector<EvtInstruction> loop = {instruction(EVENT_Jmp, 0, 0)};
    EXPECT_TRUE(runs(loop, {label(0), go(0)}));
    EXPECT_FALSE(runs(loop, {}));
}
