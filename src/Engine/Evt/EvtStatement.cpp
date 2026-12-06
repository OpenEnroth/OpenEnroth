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

namespace {

/**
 * Turns the blocks of a graph into statements, see `structureEvtFlowGraph`.
 */
class Structurer {
 public:
    explicit Structurer(const EvtFlowGraph &graph) : _graph(graph), _entryCounts(entryCounts(graph)), _joins(graph.blocks.size()) {
        std::vector<int> dominators = immediateDominators(graph);
        for (size_t block = 1; block < graph.blocks.size(); block++)
            if (isJoin(block))
                _joins[dominators[block]].push_back(block);
    }

    /**
     * @param block                     Block to turn into statements, together with every block that goes with it.
     * @param next                      Block that runs if control falls out of the new statements, or `END`.
     * @param[out] result               Statements to add to.
     */
    void emit(int block, int next, std::vector<EvtStatement> &result) const {
        const EvtBlock &source = _graph.blocks[block];
        if (isJoin(block))
            result.push_back({EvtLabel{firstInstruction(block)}});
        for (int instruction : source.statements)
            result.push_back({EvtCall{instruction}});

        const std::vector<int> &joins = _joins[block];
        int inner = joins.empty() ? next : joins[0]; // What control falls into out of the statement that ends the block.
        if (source.exit == EVT_INSTRUCTION_CONDITION) {
            assert(source.successors[0] != source.successors[1]);
            EvtIf branch = {source.selector};
            jump(source.successors[0], inner, branch.otherwise);
            jump(source.successors[1], inner, branch.then);
            result.push_back({std::move(branch)});
        } else if (source.exit == EVT_INSTRUCTION_RANDOM_JUMP) {
            EvtRandom random = {source.selector};
            std::vector<int> targets; // Block that each arm leads to.
            for (int successor : source.successors) {
                int arm = std::ranges::find(targets, successor) - targets.begin();
                if (arm == targets.size()) {
                    targets.push_back(successor);
                    jump(successor, inner, random.arms.emplace_back());
                }
                random.armIndices.push_back(arm);
            }
            result.push_back({std::move(random)});
        } else {
            jump(source.successors[0], inner, result);
        }

        for (size_t i = 0; i < joins.size(); i++)
            emit(joins[i], i + 1 < joins.size() ? joins[i + 1] : next, result);
    }

 private:
    /**
     * @param block                     Block to check.
     * @return                          Whether several blocks lead to the block, so that it can't go where one of
     *                                  them jumps to it.
     */
    bool isJoin(int block) const {
        return _entryCounts[block] > 1;
    }

    /**
     * @param block                     Block to look at.
     * @return                          Instruction that the block starts with. Its step names the label of the block.
     */
    int firstInstruction(int block) const {
        const EvtBlock &source = _graph.blocks[block];
        return source.statements.empty() ? source.selector : source.statements[0];
    }

    /**
     * @param target                    Block to pass control to, or `END`.
     * @param next                      Block that runs if control falls out of the new statements, or `END`.
     * @param[out] result               Statements to add to.
     */
    void jump(int target, int next, std::vector<EvtStatement> &result) const {
        if (target == next)
            return;

        if (target == END) {
            result.push_back({EvtReturn()});
        } else if (isJoin(target)) {
            result.push_back({EvtGoto{firstInstruction(target)}});
        } else {
            emit(target, next, result);
        }
    }

 private:
    const EvtFlowGraph &_graph;
    std::vector<int> _entryCounts;
    std::vector<std::vector<int>> _joins; // For each block, the joins that it dominates immediately, in reverse postorder.
};

/**
 * Walks statements and the event that they come from side by side, see `runsLikeEvent`.
 */
class LockstepWalk {
 public:
    LockstepWalk(std::span<const EvtInstruction> instructions, EvtRunMode mode) : _instructions(instructions), _mode(mode) {}

    bool run(std::span<const EvtStatement> statements, int entry) {
        return matches(lowerAll(statements, END), entry);
    }

 private:
    /**
     * A place in the statements where an instruction runs, or where a `goto` is.
     */
    struct Step {
        int instruction = END; // Instruction that runs here, `END` for a `goto`.
        int label = END; // Instruction that names the label of a `goto`.
        std::vector<int> next; // Steps that can run next, in the order of `evtSuccessors`. A step can be `END`.
    };

    static constexpr int SPINS = -2; // Stands for a loop that never runs an instruction.
    static constexpr int BROKEN = -3; // Stands for a `goto` to a label that doesn't exist.

    /**
     * @param statements                Statements to turn into steps.
     * @param after                     Step that runs once control falls out of the statements.
     * @return                          Step that the statements start with.
     */
    int lowerAll(std::span<const EvtStatement> statements, int after) {
        int result = after;
        for (const EvtStatement &statement : statements | std::views::reverse)
            result = lower(statement, result);
        return result;
    }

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

                Step step = {random.instruction};
                for (int arm : random.armIndices)
                    step.next.push_back(arms[arm]);
                return add(std::move(step));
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

    int add(Step step) {
        _steps.push_back(std::move(step));
        return _steps.size() - 1;
    }

    /**
     * @param step                      Step to start from.
     * @return                          The first step from there that runs an instruction. `END`, `SPINS` or `BROKEN`
     *                                  if there is none.
     */
    int skipGotos(int step) const {
        for (size_t hops = 0; step != END && _steps[step].instruction == END; hops++) {
            auto pos = _labels.find(_steps[step].label);
            if (pos == _labels.end())
                return BROKEN;
            if (hops > _steps.size())
                return SPINS;
            step = pos->second;
        }
        return step;
    }

    /**
     * @param index                     Instruction to start from.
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

    bool matches(int step, int index) {
        step = skipGotos(step);
        index = skipSilent(index);
        if (step < 0 || index < 0)
            return step == index;
        if (!_visited.emplace(step, index).second)
            return true;

        std::vector<int> successors = evtSuccessors(_instructions, index, _mode);
        const std::vector<int> &next = _steps[step].next;
        if (_steps[step].instruction != index || next.size() != successors.size())
            return false;
        for (size_t i = 0; i < next.size(); i++)
            if (!matches(next[i], successors[i]))
                return false;
        return true;
    }

 private:
    std::span<const EvtInstruction> _instructions;
    EvtRunMode _mode;
    std::vector<Step> _steps;
    std::unordered_map<int, int> _labels; // Step that a label stands at, by the instruction that names the label.
    std::set<std::pair<int, int>> _visited; // Pairs of a step and an instruction that were already compared.
};

} // namespace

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
    if (graph.blocks.empty())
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
