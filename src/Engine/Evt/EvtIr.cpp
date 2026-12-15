#include "EvtIr.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

static constexpr int END = EvtFlowGraph::END;

/**
 * @param block                         Block to check, together with the blocks inside it.
 * @param[in,out] labels                Labels found so far, by the instruction that names each.
 * @param[in,out] visible               Labels of the blocks around this one. A goto in the block can lead to them
 *                                      too.
 * @return                              Whether each goto leads to a label that it can see, and no label repeats.
 */
static bool hasValidLabels(const EvtIrNode &block, std::set<int> &labels, std::vector<int> &visible) {
    size_t outerSize = visible.size();
    for (const EvtIrNode &statement : block.children) {
        if (statement.kind == EVT_IR_LABEL) {
            if (!labels.insert(statement.instruction).second)
                return false;
            visible.push_back(statement.instruction);
        }
    }

    for (const EvtIrNode &statement : block.children) {
        if (statement.kind == EVT_IR_GOTO && !std::ranges::contains(visible, statement.instruction))
            return false;
        for (const EvtIrNode &inner : statement.children)
            if (inner.kind == EVT_IR_BLOCK && !hasValidLabels(inner, labels, visible))
                return false;
    }

    visible.resize(outerSize);
    return true;
}

namespace {

/**
 * Turns the nodes of a graph into statements. A node that only one other node leads to goes right where that node
 * jumps to it. A node that several lead to is a join. It goes under a label, after the statement of its immediate
 * dominator, where each of them can either fall into it or reach it with a goto.
 */
class Structurer {
 public:
    explicit Structurer(const EvtFlowGraph &graph) : _graph(graph), _entryCounts(entryCounts(graph)), _joins(graph.nodes.size()) {
        std::vector<int> dominators = immediateDominators(graph);
        for (size_t node = 1; node < graph.nodes.size(); node++)
            if (isJoin(node))
                _joins[dominators[node]].push_back(node);
    }

    /**
     * @param node                      Node to turn into statements, together with every node that goes with it.
     * @param next                      Node that runs if control falls out of the new statements, or `END`.
     * @param[out] block                Block to add the statements to.
     */
    void emit(int node, int next, EvtIrNode &block) const {
        const EvtFlowNode &source = _graph.nodes[node];
        if (isJoin(node))
            block.children.push_back({EVT_IR_LABEL, source.instruction});

        const std::vector<int> &joins = _joins[node];
        int inner = joins.empty() ? next : joins[0]; // What control falls into out of the statement of the node.
        switch (source.kind) {
        case EVT_FLOW_NODE_PASS:
            assert(source.successors[0] == node);
            jump(source.successors[0], inner, block);
            break;
        case EVT_FLOW_NODE_ACTION:
            block.children.push_back({EVT_IR_ACTION, source.instruction});
            jump(source.successors[0], inner, block);
            break;
        case EVT_FLOW_NODE_CONDITION: {
            assert(source.successors[0] != source.successors[1]);
            EvtIrNode branch = {EVT_IR_IF};
            branch.children.resize(3);
            branch.children[0] = {EVT_IR_CHECK, source.instruction};
            jump(source.successors[1], inner, branch.children[1]);
            jump(source.successors[0], inner, branch.children[2]);
            block.children.push_back(std::move(branch));
            break;
        }
        case EVT_FLOW_NODE_RANDOM_JUMP: {
            EvtIrNode random = {EVT_IR_RANDOM, source.instruction};
            std::vector<int> targets; // Node that each arm leads to.
            for (int successor : source.successors) {
                int arm = std::ranges::find(targets, successor) - targets.begin();
                if (arm == targets.size()) {
                    targets.push_back(successor);
                    jump(successor, inner, random.children.emplace_back());
                }
                random.armIndices.push_back(arm);
            }
            block.children.push_back(std::move(random));
            break;
        }
        }

        for (size_t i = 0; i < joins.size(); i++)
            emit(joins[i], i + 1 < joins.size() ? joins[i + 1] : next, block);
    }

 private:
    bool isJoin(int node) const {
        return _entryCounts[node] > 1;
    }

    /**
     * @param target                    Node to pass control to, or `END`.
     * @param next                      Node that runs if control falls out of the new statements, or `END`.
     * @param[out] block                Block to add the statements to.
     */
    void jump(int target, int next, EvtIrNode &block) const {
        if (target == next)
            return;

        if (target == END) {
            block.children.push_back({EVT_IR_RETURN});
        } else if (isJoin(target)) {
            block.children.push_back({EVT_IR_GOTO, _graph.nodes[target].instruction});
        } else {
            emit(target, next, block);
        }
    }

 private:
    const EvtFlowGraph &_graph;
    std::vector<int> _entryCounts;
    std::vector<std::vector<int>> _joins; // For each node, the joins that it dominates immediately, in reverse postorder.
};

/**
 * Walks a block and the event that it comes from side by side, see `runsLikeEvent`.
 */
class LockstepWalk {
 public:
    LockstepWalk(std::span<const EvtInstruction> instructions, EvtRunMode mode) : _instructions(instructions), _mode(mode) {}

    bool run(const EvtIrNode &block, int entry) {
        std::set<int> labels;
        std::vector<int> visible;
        return hasValidShape(block) && hasValidLabels(block, labels, visible) && matches(flatten(block, END), entry);
    }

 private:
    bool hasValidShape(const EvtIrNode &block) const {
        return block.kind == EVT_IR_BLOCK && std::ranges::all_of(block.children, [&](const EvtIrNode &statement) { return isValidStatement(statement); });
    }

    bool hasInstruction(const EvtIrNode &node) const {
        return static_cast<size_t>(node.instruction) < _instructions.size();
    }

    bool isMadeOf(const EvtIrNode &node, EvtInstructionKind kind) const {
        return hasInstruction(node) && evtInstructionKind(_instructions[node.instruction], _mode) == kind;
    }

    bool isValidCondition(const EvtIrNode &condition) const {
        if (condition.kind == EVT_IR_NOT)
            return condition.children.size() == 1 && isValidCondition(condition.children[0]);
        return condition.kind == EVT_IR_CHECK && condition.children.empty() && isMadeOf(condition, EVT_INSTRUCTION_CONDITION);
    }

    /**
     * @param statement                 Node to check, together with the nodes inside it.
     * @return                          Whether it's a statement of a kind that its instruction can turn into, and
     *                                  holds what its kind takes.
     */
    bool isValidStatement(const EvtIrNode &statement) const {
        std::span<const EvtIrNode> children = statement.children;
        auto areBlocks = [&](std::span<const EvtIrNode> nodes) {
            return std::ranges::all_of(nodes, [&](const EvtIrNode &node) { return hasValidShape(node); });
        };

        switch (statement.kind) {
        case EVT_IR_ACTION:
            return children.empty() && (isMadeOf(statement, EVT_INSTRUCTION_ACTION) || isMadeOf(statement, EVT_INSTRUCTION_CONDITION));
        case EVT_IR_IF:
            return (children.size() == 2 || children.size() == 3) && isValidCondition(children[0]) && areBlocks(children.subspan(1));
        case EVT_IR_RANDOM: {
            std::set<int> picked(statement.armIndices.begin(), statement.armIndices.end());
            bool hasIdleNumber = picked.erase(-1) != 0;
            int armCount = children.size() - hasElse(statement);
            bool isEachArmPicked = std::ranges::equal(picked, std::views::iota(0, armCount));
            bool hasValidElse = !hasElse(statement) || (hasIdleNumber && armCount > 0); // An else needs a number to run for and an if before it.
            return isMadeOf(statement, EVT_INSTRUCTION_RANDOM_JUMP) && areBlocks(children) && isEachArmPicked && hasValidElse;
        }
        case EVT_IR_LABEL:
        case EVT_IR_GOTO: // A step names a label, and only the first instruction of a step ever runs.
            return children.empty() && hasInstruction(statement) && evtInstructionAt(_instructions, _instructions[statement.instruction].step) == statement.instruction;
        case EVT_IR_RETURN:
            return children.empty();
        default:
            return false; // A block is what holds statements, and a condition is what an if checks.
        }
    }

    /**
     * A place in a block where an instruction runs, or where a goto is.
     */
    struct Point {
        int instruction = END; // Instruction that runs here, `END` for a goto.
        int label = END; // Instruction that names the label of a goto.
        std::vector<int> next; // Points that control can go to from here, in the order of `evtSuccessors`. Any of them can be `END`.
    };

    static constexpr int SPINS = -2; // Stands for a loop that never runs an instruction.

    /**
     * @param block                     Block to turn into points.
     * @param after                     Point that control goes to once it falls out of the block.
     * @return                          Point that the block starts with.
     */
    int flatten(const EvtIrNode &block, int after) {
        int result = after;
        for (const EvtIrNode &statement : block.children | std::views::reverse)
            result = flattenStatement(statement, result);
        return result;
    }

    int flattenStatement(const EvtIrNode &statement, int next) {
        switch (statement.kind) {
        case EVT_IR_ACTION: {
            // A condition that is run for nothing goes on the same way whether it holds or fails.
            bool isCondition = evtInstructionKind(_instructions[statement.instruction], _mode) == EVT_INSTRUCTION_CONDITION;
            return add({statement.instruction, END, std::vector<int>(isCondition ? 2 : 1, next)});
        }
        case EVT_IR_IF: {
            int holds = flatten(statement.children[1], next);
            int fails = statement.children.size() > 2 ? flatten(statement.children[2], next) : next;
            return flattenCondition(statement.children[0], holds, fails);
        }
        case EVT_IR_RANDOM: {
            std::vector<int> arms;
            for (const EvtIrNode &arm : statement.children)
                arms.push_back(flatten(arm, next));

            int idle = hasElse(statement) ? arms.back() : next; // Where a number that picks no arm goes.
            Point point = {statement.instruction};
            for (int arm : statement.armIndices)
                point.next.push_back(arm == -1 ? idle : arms[arm]);
            return add(std::move(point));
        }
        case EVT_IR_LABEL:
            _labels[statement.instruction] = next;
            return next;
        case EVT_IR_GOTO:
            return add({END, statement.instruction});
        case EVT_IR_RETURN:
            return END;
        case EVT_IR_BLOCK:
        case EVT_IR_CHECK:
        case EVT_IR_NOT:
            break; // These aren't statements.
        }

        assert(false);
        return END;
    }

    int flattenCondition(const EvtIrNode &condition, int holds, int fails) {
        if (condition.kind == EVT_IR_NOT)
            return flattenCondition(condition.children[0], fails, holds);
        return add({condition.instruction, END, {fails, holds}});
    }

    int add(Point point) {
        _points.push_back(std::move(point));
        return _points.size() - 1;
    }

    /**
     * @param point                     Point to start from, or `END`.
     * @return                          The first point from there that runs an instruction. `END` or `SPINS` if there
     *                                  is none.
     */
    int skipGotos(int point) const {
        for (size_t hops = 0; point != END && _points[point].instruction == END; hops++) {
            if (hops > _points.size())
                return SPINS;
            point = _labels.at(_points[point].label);
        }
        return point;
    }

    /**
     * @param index                     Instruction to start from, or `END`.
     * @return                          The first instruction from there that a statement is made of. `END` or `SPINS`
     *                                  if there is none.
     */
    int skipSilent(int index) const {
        for (size_t hops = 0; index != END; hops++) {
            EvtInstructionKind kind = evtInstructionKind(_instructions[index], _mode);
            if (kind == EVT_INSTRUCTION_EXIT)
                return END;
            if (kind != EVT_INSTRUCTION_NOP && kind != EVT_INSTRUCTION_JUMP)
                break;
            if (hops > _instructions.size())
                return SPINS;
            index = evtSuccessors(_instructions, index, _mode)[0];
        }
        return index;
    }

    /**
     * @param point                     Point that the block is at, or `END`.
     * @param index                     Instruction that the event is at, or `END`.
     * @return                          Whether the block and the event run the same instructions from there on.
     */
    bool matches(int point, int index) {
        point = skipGotos(point);
        index = skipSilent(index);
        if (point < 0 || index < 0)
            return point == index;
        if (!_visited.emplace(point, index).second)
            return true;

        std::vector<int> successors = evtSuccessors(_instructions, index, _mode);
        const std::vector<int> &next = _points[point].next;
        if (_points[point].instruction != index || next.size() != successors.size())
            return false;
        for (size_t i = 0; i < next.size(); i++)
            if (!matches(next[i], successors[i]))
                return false;
        return true;
    }

 private:
    std::span<const EvtInstruction> _instructions;
    EvtRunMode _mode;
    std::vector<Point> _points;
    std::unordered_map<int, int> _labels; // Point that a label stands at, by the instruction that names the label.
    std::set<std::pair<int, int>> _visited; // Pairs of a point and an instruction that were already compared.
};

} // namespace

static void collectGotoTargets(const EvtIrNode &node, std::set<int> &targets) {
    if (node.kind == EVT_IR_GOTO)
        targets.insert(node.instruction);
    for (const EvtIrNode &child : node.children)
        collectGotoTargets(child, targets);
}

static void dropUnusedLabels(EvtIrNode &node, const std::set<int> &targets) {
    std::erase_if(node.children, [&](const EvtIrNode &child) {
        return child.kind == EVT_IR_LABEL && !targets.contains(child.instruction);
    });
    for (EvtIrNode &child : node.children)
        dropUnusedLabels(child, targets);
}

/**
 * Brings ifs and random jumps to the form that a script is written in. An if with nothing to do when its condition
 * holds is turned around, and an else that does nothing goes away. A random jump loses the arms that do nothing. If
 * every number still picks an arm then, and there is more than one arm, the last arm becomes the block for the numbers
 * that pick none, which is an else.
 *
 * @param[in,out] node                  Node to go over, together with the nodes inside it. It must be as the
 *                                      structurer makes it, with a check and two blocks in each if, and an arm for
 *                                      each number of a random jump.
 */
static void tidyBranches(EvtIrNode &node) {
    for (EvtIrNode &child : node.children)
        tidyBranches(child);

    if (node.kind == EVT_IR_IF) {
        assert(node.children.size() == 3 && node.children[0].kind == EVT_IR_CHECK);

        if (node.children[1].children.empty()) {
            EvtIrNode negation = {EVT_IR_NOT};
            negation.children.push_back(std::move(node.children[0]));
            node.children[0] = std::move(negation);
            std::swap(node.children[1], node.children[2]);
        }
        if (node.children[2].children.empty())
            node.children.pop_back();
    } else if (node.kind == EVT_IR_RANDOM) {
        assert(!std::ranges::contains(node.armIndices, -1));

        std::vector<int> newIndices; // Where each arm ends up, -1 if it goes away.
        int count = 0;
        for (const EvtIrNode &arm : node.children)
            newIndices.push_back(arm.children.empty() ? -1 : count++);

        bool isEachArmKept = count == node.children.size();
        std::erase_if(node.children, [](const EvtIrNode &arm) { return arm.children.empty(); });
        for (int &arm : node.armIndices)
            arm = newIndices[arm];

        if (count > 1 && isEachArmKept)
            std::ranges::replace(node.armIndices, count - 1, -1);
    }
}

bool hasElse(const EvtIrNode &random) {
    return !random.children.empty() && !std::ranges::contains(random.armIndices, static_cast<int>(random.children.size()) - 1);
}

EvtIrNode structureEvtFlowGraph(const EvtFlowGraph &graph) {
    EvtIrNode result;
    if (graph.nodes.empty())
        return result;

    Structurer(graph).emit(0, END, result);

    std::set<int> targets;
    collectGotoTargets(result, targets);
    dropUnusedLabels(result, targets);
    tidyBranches(result);
    return result;
}

bool runsLikeEvent(const EvtIrNode &block, std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode) {
    return LockstepWalk(instructions, mode).run(block, entry);
}
