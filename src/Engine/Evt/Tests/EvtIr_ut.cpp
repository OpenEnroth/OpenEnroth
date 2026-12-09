#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtIr.h"

static EvtInstruction instruction(EvtOpcode opcode, int step, int target = 0) {
    EvtInstruction result(opcode);
    result.step = step;
    result.target_step = target;
    return result;
}

static EvtIrNode block(std::vector<EvtIrNode> statements) {
    EvtIrNode result;
    result.children = std::move(statements);
    return result;
}

static EvtIrNode action(int instruction) {
    return {EVT_IR_ACTION, instruction};
}

static EvtIrNode branch(int condition, std::vector<EvtIrNode> holds, std::vector<EvtIrNode> fails) {
    EvtIrNode result = {EVT_IR_IF, condition};
    result.children = {block(std::move(holds)), block(std::move(fails))};
    return result;
}

static EvtIrNode label(int instruction) {
    return {EVT_IR_LABEL, instruction};
}

static EvtIrNode go(int instruction) {
    return {EVT_IR_GOTO, instruction};
}

static bool runs(const std::vector<EvtInstruction> &event, std::vector<EvtIrNode> statements) {
    return runsLikeEvent(block(std::move(statements)), event, 0, EVT_RUN_EVENT);
}

UNIT_TEST(EvtIr, RunsLikeEvent) {
    // A block should run like an event only if it runs the event's instructions in the event's order, whichever way
    // its condition goes.
    std::vector<EvtInstruction> event = {
        instruction(EVENT_Compare, 0, 2),
        instruction(EVENT_Add, 1),
        instruction(EVENT_Subtract, 2),
    };

    EXPECT_TRUE(runs(event, {branch(0, {}, {action(1)}), action(2)}));
    EXPECT_FALSE(runs(event, {branch(0, {action(1)}, {}), action(2)})); // The wrong way around.
    EXPECT_FALSE(runs(event, {branch(0, {}, {}), action(2)})); // An action is missing.
    EXPECT_FALSE(runs(event, {branch(0, {}, {action(1)}), action(2), action(2)})); // An action too many.
    EXPECT_FALSE(runs(event, {action(2), branch(0, {}, {action(1)})})); // The wrong order.
    EXPECT_FALSE(runs(event, {branch(0, {}, {action(1)})})); // Ends too early.
}

UNIT_TEST(EvtIr, RunsLikeEventWithGotos) {
    // A block should run like an event only if every goto leads to a label that Lua lets it see, and no label repeats.
    std::vector<EvtInstruction> event = {
        instruction(EVENT_Compare, 0, 3),
        instruction(EVENT_Add, 1),
        instruction(EVENT_Jmp, 2, 4),
        instruction(EVENT_Subtract, 3),
        instruction(EVENT_Set, 4),
    };

    EXPECT_TRUE(runs(event, {branch(0, {action(3)}, {action(1), go(4)}), label(4), action(4)}));
    EXPECT_FALSE(runs(event, {branch(0, {action(3)}, {action(1), go(3)}), label(4), action(4)})); // No such label.
    EXPECT_FALSE(runs(event, {branch(0, {action(3), label(4)}, {action(1), go(4)}), action(4)})); // The label is inside the other branch.
    EXPECT_FALSE(runs(event, {branch(0, {action(3)}, {action(1), go(4)}), label(4), label(4), action(4)})); // The label is there twice.

    // A loop that never runs an instruction is the same on both sides.
    std::vector<EvtInstruction> loop = {instruction(EVENT_Jmp, 0, 0)};
    EXPECT_TRUE(runs(loop, {label(0), go(0)}));
    EXPECT_FALSE(runs(loop, {}));
}

UNIT_TEST(EvtIr, RunsLikeEventShape) {
    // A block should run like an event only if each node is of a kind that its instruction can turn into, and holds
    // what its kind takes.
    EvtInstruction roll = instruction(EVENT_RandomGoTo, 0);
    roll.data.random_goto_descr = {{1, 2}, 2};
    std::vector<EvtInstruction> event = {roll, instruction(EVENT_Add, 1), instruction(EVENT_Subtract, 2), instruction(EVENT_Set, 2)};
    EvtIrNode random = {EVT_IR_RANDOM, 0, {0, 1}, {block({action(1)}), block({})}};

    EXPECT_TRUE(runs(event, {random, action(2)}));
    EXPECT_FALSE(runs(event, {branch(0, {}, {action(1)}), action(2)})); // An if can't check a random jump, even with as many ways out.
    EXPECT_FALSE(runs(event, {EvtIrNode{EVT_IR_RANDOM, 0, {0, 1}, {block({action(1)}), block({}), block({})}}, action(2)})); // No number picks the last arm.
    EXPECT_FALSE(runs(event, {random, EvtIrNode{EVT_IR_ACTION, 2, {}, {block({})}}})); // An action holds nothing.
    EXPECT_FALSE(runs(event, {random, block({action(2)})})); // A block isn't a statement.
    EXPECT_FALSE(runs(event, {random, EvtIrNode{EVT_IR_ACTION}})); // No instruction.
    EXPECT_FALSE(runs(event, {random, label(3), action(2)})); // The label's step has an instruction before this one.
}
