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

static EvtIrNode check(int instruction) {
    return {EVT_IR_CHECK, instruction};
}

static EvtIrNode negation(EvtIrNode condition) {
    EvtIrNode result = {EVT_IR_NOT};
    result.children.push_back(std::move(condition));
    return result;
}

static EvtIrNode branch(EvtIrNode condition, std::vector<EvtIrNode> holds, std::vector<EvtIrNode> fails) {
    EvtIrNode result = {EVT_IR_IF};
    result.children = {std::move(condition), block(std::move(holds)), block(std::move(fails))};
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

    EXPECT_TRUE(runs(event, {branch(check(0), {}, {action(1)}), action(2)}));
    EXPECT_FALSE(runs(event, {branch(check(0), {action(1)}, {}), action(2)})); // The wrong way around.
    EXPECT_FALSE(runs(event, {branch(check(0), {}, {}), action(2)})); // An action is missing.
    EXPECT_FALSE(runs(event, {branch(check(0), {}, {action(1)}), action(2), action(2)})); // An action too many.
    EXPECT_FALSE(runs(event, {action(2), branch(check(0), {}, {action(1)})})); // The wrong order.
    EXPECT_FALSE(runs(event, {branch(check(0), {}, {action(1)})})); // Ends too early.

    // A negation should turn an if around, and an if should do without its second block.
    EvtIrNode turned = branch(negation(check(0)), {action(1)}, {});
    EXPECT_TRUE(runs(event, {turned, action(2)}));
    turned.children.pop_back();
    EXPECT_TRUE(runs(event, {turned, action(2)}));
    EXPECT_FALSE(runs(event, {branch(negation(check(0)), {}, {action(1)}), action(2)}));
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

    EXPECT_TRUE(runs(event, {branch(check(0), {action(3)}, {action(1), go(4)}), label(4), action(4)}));
    EXPECT_FALSE(runs(event, {branch(check(0), {action(3)}, {action(1), go(3)}), label(4), action(4)})); // No such label.
    EXPECT_FALSE(runs(event, {branch(check(0), {action(3), label(4)}, {action(1), go(4)}), action(4)})); // The label is inside the other branch.
    EXPECT_FALSE(runs(event, {branch(check(0), {action(3)}, {action(1), go(4)}), label(4), label(4), action(4)})); // The label is there twice.

    // A loop that never runs an instruction is the same on both sides.
    std::vector<EvtInstruction> loop = {instruction(EVENT_Jmp, 0, 0)};
    EXPECT_TRUE(runs(loop, {label(0), go(0)}));
    EXPECT_FALSE(runs(loop, {}));
}

UNIT_TEST(EvtIr, RunsLikeEventWithRandomJump) {
    // A number of a random jump should run the arm that it picks. A number that picks none should run the block after
    // the arms if there is one, and nothing if there isn't.
    EvtInstruction roll = instruction(EVENT_RandomGoTo, 0);
    roll.data.random_goto_descr = {{1, 3, 5}, 3};
    std::vector<EvtInstruction> event = {
        roll,
        instruction(EVENT_Add, 1),
        instruction(EVENT_Exit, 2),
        instruction(EVENT_Subtract, 3),
        instruction(EVENT_Exit, 4),
        instruction(EVENT_Set, 5),
    };

    std::vector<EvtIrNode> arms = {block({action(1)}), block({action(3)}), block({action(5)})};
    EXPECT_TRUE(runs(event, {EvtIrNode{EVT_IR_RANDOM, 0, {0, 1, 2}, arms}}));
    EXPECT_TRUE(runs(event, {EvtIrNode{EVT_IR_RANDOM, 0, {0, 1, -1}, arms}})); // The last block is for the number that picks no arm.
    EXPECT_FALSE(runs(event, {EvtIrNode{EVT_IR_RANDOM, 0, {1, 0, -1}, arms}})); // The numbers pick the wrong arms.

    std::vector<EvtIrNode> ending = {block({action(1), EvtIrNode{EVT_IR_RETURN}}), block({action(3), EvtIrNode{EVT_IR_RETURN}})};
    EXPECT_TRUE(runs(event, {EvtIrNode{EVT_IR_RANDOM, 0, {0, 1, -1}, ending}, action(5)}));

    // The block for the numbers that pick no arm is written as an else, so there should be an arm before it.
    roll.data.random_goto_descr = {{1, 1}, 2};
    std::vector<EvtInstruction> same = {roll, instruction(EVENT_Add, 1)};
    EXPECT_TRUE(runs(same, {EvtIrNode{EVT_IR_RANDOM, 0, {0, 0}, {block({action(1)})}}}));
    EXPECT_FALSE(runs(same, {EvtIrNode{EVT_IR_RANDOM, 0, {-1, -1}, {block({action(1)})}}}));
}

UNIT_TEST(EvtIr, RunsLikeEventShape) {
    // A block should run like an event only if each node is of a kind that its instruction can turn into, and holds
    // what its kind takes.
    EvtInstruction roll = instruction(EVENT_RandomGoTo, 0);
    roll.data.random_goto_descr = {{1, 2}, 2};
    std::vector<EvtInstruction> event = {roll, instruction(EVENT_Add, 1), instruction(EVENT_Subtract, 2), instruction(EVENT_Set, 2)};
    EvtIrNode random = {EVT_IR_RANDOM, 0, {0, 1}, {block({action(1)}), block({})}};

    EXPECT_TRUE(runs(event, {random, action(2)}));
    EXPECT_FALSE(runs(event, {branch(check(0), {}, {action(1)}), action(2)})); // An if can't check a random jump, even with as many ways out.
    EXPECT_FALSE(runs(event, {EvtIrNode{EVT_IR_RANDOM, 0, {0, 1}, {block({action(1)}), block({}), block({})}}, action(2)})); // No number runs the last block.
    EXPECT_FALSE(runs(event, {EvtIrNode{EVT_IR_RANDOM, 0, {0, 2}, {block({action(1)}), block({action(3)}), block({})}}, action(2)})); // No number picks the middle arm.
    EXPECT_FALSE(runs(event, {random, EvtIrNode{EVT_IR_ACTION, 2, {}, {block({})}}})); // An action holds nothing.
    EXPECT_FALSE(runs(event, {random, block({action(2)})})); // A block isn't a statement.
    EXPECT_FALSE(runs(event, {random, check(2)})); // Neither is a condition.
    EXPECT_FALSE(runs(event, {random, EvtIrNode{EVT_IR_ACTION}})); // No instruction.
    EXPECT_FALSE(runs(event, {random, label(3), action(2)})); // The label's step has an instruction before this one.
}
