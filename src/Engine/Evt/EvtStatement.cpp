#include "EvtStatement.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Utility/Overload.h"

static constexpr int END = EvtFlowGraph::END;

/**
 * @param statement                     Statement to look into.
 * @param function                      Called as `function(body)` for each list of statements that sits right inside
 *                                      the statement.
 */
template<class Statement, class Function>
static void forEachBody(Statement &statement, Function &&function) {
    if (auto *branch = std::get_if<EvtIf>(&statement.data)) {
        function(branch->then);
        function(branch->otherwise);
    } else if (auto *random = std::get_if<EvtRandom>(&statement.data)) {
        for (auto &arm : random->arms)
            function(arm);
    }
}

/**
 * @param statements                    Statements to check, together with the statements inside them.
 * @param[in,out] labels                Labels found so far, by the instruction that names each.
 * @param[in,out] visible               Labels that a `goto` in the statements can lead to. These are the labels of
 *                                      the lists of statements around them.
 * @return                              Whether each `goto` leads to a label that it can see, and no label repeats.
 */
static bool hasValidLabels(std::span<const EvtStatement> statements, std::set<int> &labels, std::vector<int> &visible) {
    size_t outerSize = visible.size();
    for (const EvtStatement &statement : statements) {
        if (const EvtLabel *label = std::get_if<EvtLabel>(&statement.data)) {
            if (!labels.insert(label->instruction).second)
                return false;
            visible.push_back(label->instruction);
        }
    }

    for (const EvtStatement &statement : statements) {
        const EvtGoto *jump = std::get_if<EvtGoto>(&statement.data);
        if (jump && !std::ranges::contains(visible, jump->instruction))
            return false;

        bool result = true;
        forEachBody(statement, [&](const std::vector<EvtStatement> &body) { result = result && hasValidLabels(body, labels, visible); });
        if (!result)
            return false;
    }

    visible.resize(outerSize);
    return true;
}

namespace {

/**
 * Turns the nodes of a graph into statements. A node that only one other node leads to goes right where that node
 * jumps to it. A node that several lead to is a join. It goes under a label, after the statement of its immediate
 * dominator, where each of them can either fall into it or reach it with a `goto`.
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
     * @param[out] result               Statements to add to.
     */
    void emit(int node, int next, std::vector<EvtStatement> &result) const {
        const EvtFlowNode &source = _graph.nodes[node];
        if (isJoin(node))
            result.push_back({EvtLabel{source.instruction}});

        const std::vector<int> &joins = _joins[node];
        int inner = joins.empty() ? next : joins[0]; // What control falls into out of the statement of the node.
        switch (source.kind) {
        case EVT_NODE_PASS:
            assert(source.successors[0] == node);
            jump(source.successors[0], inner, result);
            break;
        case EVT_NODE_ACTION:
            result.push_back({EvtCall{source.instruction}});
            jump(source.successors[0], inner, result);
            break;
        case EVT_NODE_CONDITION: {
            assert(source.successors[0] != source.successors[1]);
            EvtIf branch = {source.instruction};
            jump(source.successors[0], inner, branch.otherwise);
            jump(source.successors[1], inner, branch.then);
            result.push_back({std::move(branch)});
            break;
        }
        case EVT_NODE_RANDOM_JUMP: {
            EvtRandom random = {source.instruction};
            std::vector<int> targets; // Node that each arm leads to.
            for (int successor : source.successors) {
                int arm = std::ranges::find(targets, successor) - targets.begin();
                if (arm == targets.size()) {
                    targets.push_back(successor);
                    jump(successor, inner, random.arms.emplace_back());
                }
                random.armIndices.push_back(arm);
            }
            result.push_back({std::move(random)});
            break;
        }
        }

        for (size_t i = 0; i < joins.size(); i++)
            emit(joins[i], i + 1 < joins.size() ? joins[i + 1] : next, result);
    }

 private:
    bool isJoin(int node) const {
        return _entryCounts[node] > 1;
    }

    /**
     * @param target                    Node to pass control to, or `END`.
     * @param next                      Node that runs if control falls out of the new statements, or `END`.
     * @param[out] result               Statements to add to.
     */
    void jump(int target, int next, std::vector<EvtStatement> &result) const {
        if (target == next)
            return;

        if (target == END) {
            result.push_back({EvtReturn()});
        } else if (isJoin(target)) {
            result.push_back({EvtGoto{_graph.nodes[target].instruction}});
        } else {
            emit(target, next, result);
        }
    }

 private:
    const EvtFlowGraph &_graph;
    std::vector<int> _entryCounts;
    std::vector<std::vector<int>> _joins; // For each node, the joins that it dominates immediately, in reverse postorder.
};

/**
 * Walks statements and the event that they come from side by side, see `runsLikeEvent`.
 */
class LockstepWalk {
 public:
    LockstepWalk(std::span<const EvtInstruction> instructions, EvtRunMode mode) : _instructions(instructions), _mode(mode) {}

    bool run(std::span<const EvtStatement> statements, int entry) {
        std::set<int> labels;
        std::vector<int> visible;
        return hasValidLabels(statements, labels, visible) && matches(lowerAll(statements, END), entry);
    }

 private:
    /**
     * A place in the statements where an instruction runs, or where a `goto` is.
     */
    struct Point {
        int instruction = END; // Instruction that runs here, `END` for a `goto`.
        int label = END; // Instruction that names the label of a `goto`.
        std::vector<int> next; // Points that control can go to from here, in the order of `evtSuccessors`. One can be `END`.
    };

    static constexpr int SPINS = -2; // Stands for a loop that never runs an instruction.

    /**
     * @param statements                Statements to turn into points.
     * @param after                     Point that control goes to once it falls out of the statements.
     * @return                          Point that the statements start with.
     */
    int lowerAll(std::span<const EvtStatement> statements, int after) {
        int result = after;
        for (const EvtStatement &statement : statements | std::views::reverse)
            result = lower(statement, result);
        return result;
    }

    /**
     * @param statement                 Statement to turn into points.
     * @param next                      Point that control goes to once it falls out of the statement.
     * @return                          Point that the statement starts with.
     */
    int lower(const EvtStatement &statement, int next) {
        return std::visit(overload(
            [&](const EvtCall &call) {
                // A condition that is run for nothing goes on the same way whether it holds or fails.
                bool isCondition = evtInstructionKind(_instructions[call.instruction], _mode) == EVT_INSTRUCTION_CONDITION;
                return add({call.instruction, END, std::vector<int>(isCondition ? 2 : 1, next)});
            },
            [&](const EvtIf &branch) {
                int then = lowerAll(branch.then, next);
                int otherwise = lowerAll(branch.otherwise, next);
                return add({branch.condition, END, branch.isNegated ? std::vector<int>{then, otherwise} : std::vector<int>{otherwise, then}});
            },
            [&](const EvtRandom &random) {
                std::vector<int> arms;
                for (const std::vector<EvtStatement> &arm : random.arms)
                    arms.push_back(lowerAll(arm, next));

                Point point = {random.instruction};
                for (int arm : random.armIndices)
                    point.next.push_back(arms[arm]);
                return add(std::move(point));
            },
            [&](const EvtLabel &label) {
                _labels[label.instruction] = next;
                return next;
            },
            [&](const EvtGoto &jump) {
                return add({END, jump.instruction});
            },
            [&](const EvtReturn &) {
                return END;
            }
        ), statement.data);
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
     * @param point                     Point that the statements are at, or `END`.
     * @param index                     Instruction that the event is at, or `END`.
     * @return                          Whether the statements and the event run the same instructions from there on.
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

static void collectGotoTargets(const std::vector<EvtStatement> &statements, std::set<int> &targets) {
    for (const EvtStatement &statement : statements) {
        if (const EvtGoto *jump = std::get_if<EvtGoto>(&statement.data))
            targets.insert(jump->instruction);
        forEachBody(statement, [&](const std::vector<EvtStatement> &body) { collectGotoTargets(body, targets); });
    }
}

static void dropUnusedLabels(std::vector<EvtStatement> &statements, const std::set<int> &targets) {
    std::erase_if(statements, [&](const EvtStatement &statement) {
        const EvtLabel *label = std::get_if<EvtLabel>(&statement.data);
        return label && !targets.contains(label->instruction);
    });
    for (EvtStatement &statement : statements)
        forEachBody(statement, [&](std::vector<EvtStatement> &body) { dropUnusedLabels(body, targets); });
}

/**
 * Turns each `if` that has nothing under `then` around, so that it has.
 *
 * @param[in,out] statements            Statements to change, together with the statements inside them.
 */
static void fillThenBranches(std::vector<EvtStatement> &statements) {
    for (EvtStatement &statement : statements) {
        forEachBody(statement, [](std::vector<EvtStatement> &body) { fillThenBranches(body); });

        EvtIf *branch = std::get_if<EvtIf>(&statement.data);
        if (branch && branch->then.empty()) {
            std::swap(branch->then, branch->otherwise);
            branch->isNegated = !branch->isNegated;
        }
    }
}

std::vector<EvtStatement> structureEvtFlowGraph(const EvtFlowGraph &graph) {
    std::vector<EvtStatement> result;
    if (graph.nodes.empty())
        return result;

    Structurer(graph).emit(0, END, result);

    std::set<int> targets;
    collectGotoTargets(result, targets);
    dropUnusedLabels(result, targets);
    fillThenBranches(result);
    return result;
}

bool runsLikeEvent(std::span<const EvtStatement> statements, std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode) {
    return LockstepWalk(instructions, mode).run(statements, entry);
}
