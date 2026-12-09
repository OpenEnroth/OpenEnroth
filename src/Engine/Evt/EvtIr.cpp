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
            if (!hasValidLabels(inner, labels, visible))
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
        case EVT_NODE_PASS:
            assert(source.successors[0] == node);
            jump(source.successors[0], inner, block);
            break;
        case EVT_NODE_ACTION:
            block.children.push_back({EVT_IR_ACTION, source.instruction});
            jump(source.successors[0], inner, block);
            break;
        case EVT_NODE_CONDITION: {
            assert(source.successors[0] != source.successors[1]);
            EvtIrNode branch = {EVT_IR_IF, source.instruction};
            branch.children.resize(2);
            jump(source.successors[1], inner, branch.children[0]);
            jump(source.successors[0], inner, branch.children[1]);
            block.children.push_back(std::move(branch));
            break;
        }
        case EVT_NODE_RANDOM_JUMP: {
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

    /**
     * @param statement                 Node to check, together with the nodes inside it.
     * @return                          Whether it's a statement of a kind that its instruction can turn into, and
     *                                  holds what its kind takes.
     */
    bool isValidStatement(const EvtIrNode &statement) const {
        if (statement.kind == EVT_IR_RETURN)
            return statement.children.empty();
        if (static_cast<size_t>(statement.instruction) >= _instructions.size())
            return false;
        if (!std::ranges::all_of(statement.children, [&](const EvtIrNode &child) { return hasValidShape(child); }))
            return false;

        const EvtInstruction &ir = _instructions[statement.instruction];
        EvtInstructionKind kind = evtInstructionKind(ir, _mode);
        switch (statement.kind) {
        case EVT_IR_ACTION:
            return statement.children.empty() && (kind == EVT_INSTRUCTION_ACTION || kind == EVT_INSTRUCTION_CONDITION);
        case EVT_IR_IF:
            return statement.children.size() == 2 && kind == EVT_INSTRUCTION_CONDITION;
        case EVT_IR_RANDOM: {
            std::set<int> picked(statement.armIndices.begin(), statement.armIndices.end());
            bool isEachArmPicked = std::ranges::equal(picked, std::views::iota(0, static_cast<int>(statement.children.size())));
            return isEachArmPicked && kind == EVT_INSTRUCTION_RANDOM_JUMP;
        }
        case EVT_IR_LABEL:
        case EVT_IR_GOTO:
            return statement.children.empty() && evtInstructionAt(_instructions, ir.step) == statement.instruction; // A step names a label, and only the first instruction of a step ever runs.
        default:
            return false; // A block is what holds statements, and isn't one.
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
            int holds = flatten(statement.children[0], next);
            int fails = flatten(statement.children[1], next);
            return add({statement.instruction, END, {fails, holds}});
        }
        case EVT_IR_RANDOM: {
            std::vector<int> arms;
            for (const EvtIrNode &arm : statement.children)
                arms.push_back(flatten(arm, next));

            Point point = {statement.instruction};
            for (int arm : statement.armIndices)
                point.next.push_back(arms[arm]);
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
            break; // A block is what holds statements, and isn't one.
        }

        assert(false);
        return END;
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

EvtIrNode structureEvtFlowGraph(const EvtFlowGraph &graph) {
    EvtIrNode result;
    if (graph.nodes.empty())
        return result;

    Structurer(graph).emit(0, END, result);

    std::set<int> targets;
    collectGotoTargets(result, targets);
    dropUnusedLabels(result, targets);
    return result;
}

bool runsLikeEvent(const EvtIrNode &block, std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode) {
    return LockstepWalk(instructions, mode).run(block, entry);
}
