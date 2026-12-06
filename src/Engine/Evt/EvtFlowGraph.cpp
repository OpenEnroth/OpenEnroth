#include "EvtFlowGraph.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <utility>
#include <vector>

static constexpr int END = EvtFlowGraph::END;

static bool isEmpty(const EvtBlock &block) {
    return block.statements.empty() && block.selector == -1;
}

/**
 * Makes every jump to a block that only passes control on go to where that block leads.
 *
 * @param[in,out] blocks                Blocks to change.
 * @param[in,out] entry                 Block that the event is entered at, or `END`.
 */
static void skipEmptyBlocks(std::vector<EvtBlock> &blocks, int &entry) {
    auto destination = [&](int block) {
        for (size_t hops = 0; block != END && isEmpty(blocks[block]) && hops < blocks.size(); hops++) // Empty blocks can form a loop.
            block = blocks[block].successors[0];
        return block;
    };

    entry = destination(entry);
    for (EvtBlock &block : blocks)
        for (int &successor : block.successors)
            successor = destination(successor);
}

/**
 * Turns each condition that leads to the same block either way into a statement.
 *
 * @param[in,out] blocks                Blocks to change.
 */
static void flattenConditions(std::vector<EvtBlock> &blocks) {
    for (EvtBlock &block : blocks) {
        if (block.exit != EVT_INSTRUCTION_CONDITION || block.successors[0] != block.successors[1])
            continue;

        block.statements.push_back(block.selector);
        block.exit = EVT_INSTRUCTION_JUMP;
        block.selector = -1;
        block.successors.pop_back();
    }
}

static void visitInPostorder(const std::vector<EvtBlock> &blocks, int block, std::vector<bool> &isVisited, std::vector<int> &order) {
    if (block == END || isVisited[block])
        return;

    isVisited[block] = true;
    for (int successor : blocks[block].successors | std::views::reverse) // So that what the block falls into gets the lower index.
        visitInPostorder(blocks, successor, isVisited, order);
    order.push_back(block);
}

/**
 * Drops the blocks that the entry doesn't lead to and puts the rest into reverse postorder.
 *
 * @param[in,out] blocks                Blocks to sort.
 * @param entry                         Block that the event is entered at, or `END`.
 */
static void sortBlocks(std::vector<EvtBlock> &blocks, int entry) {
    std::vector<int> order;
    std::vector<bool> isVisited(blocks.size());
    visitInPostorder(blocks, entry, isVisited, order);
    std::ranges::reverse(order);

    std::vector<int> newIndices(blocks.size(), END);
    for (size_t i = 0; i < order.size(); i++)
        newIndices[order[i]] = i;

    std::vector<EvtBlock> result;
    for (int block : order) {
        EvtBlock &sorted = result.emplace_back(std::move(blocks[block]));
        for (int &successor : sorted.successors)
            if (successor != END)
                successor = newIndices[successor];
    }
    blocks = std::move(result);
}

/**
 * Joins each block with the block that runs after it, where that one can't be entered in any other way. A block that
 * was joined to another stays in the graph, with nothing leading to it.
 *
 * @param[in,out] graph                 Graph to change.
 */
static void joinChains(EvtFlowGraph &graph) {
    std::vector<int> counts = entryCounts(graph);
    for (EvtBlock &block : graph.blocks) {
        while (block.exit == EVT_INSTRUCTION_JUMP && block.successors[0] != END && counts[block.successors[0]] == 1) {
            const EvtBlock &next = graph.blocks[block.successors[0]];
            block.statements.insert(block.statements.end(), next.statements.begin(), next.statements.end());
            block.exit = next.exit;
            block.selector = next.selector;
            block.successors = std::vector<int>(next.successors);
        }
    }
}

EvtInstructionKind evtInstructionKind(const EvtInstruction &ir, EvtRunMode mode) {
    if (mode == EVT_RUN_TOPIC_CHECK) {
        switch (ir.opcode) {
        case EVENT_Exit:
        case EVENT_EndCanShowDialogItem:
            return EVT_INSTRUCTION_EXIT;
        case EVENT_OnCanShowDialogItemCmp:
            return EVT_INSTRUCTION_CONDITION;
        case EVENT_SetCanShowDialogItem:
            return EVT_INSTRUCTION_STATEMENT;
        default:
            return EVT_INSTRUCTION_NOP;
        }
    }

    switch (ir.opcode) {
    case EVENT_Exit:
    case EVENT_OnTimer: // A trigger ends the event that runs into it. Its own handler starts at the step after it.
    case EVENT_OnLongTimer:
    case EVENT_OnMapReload:
    case EVENT_OnMapLeave:
    case EVENT_InputString: // The interpreter has no support for it and ends the event.
        return EVT_INSTRUCTION_EXIT;
    case EVENT_Jmp:
        return EVT_INSTRUCTION_JUMP;
    case EVENT_RandomGoTo:
        return EVT_INSTRUCTION_RANDOM_JUMP;
    case EVENT_Compare:
    case EVENT_CheckSkill:
    case EVENT_IsActorKilled:
    case EVENT_CheckSeason:
        return EVT_INSTRUCTION_CONDITION;
    case EVENT_OnCanShowDialogItemCmp:
    case EVENT_EndCanShowDialogItem:
    case EVENT_SetCanShowDialogItem:
    case EVENT_CanShowTopic_IsActorKilled:
        return EVT_INSTRUCTION_NOP;
    default:
        return EVT_INSTRUCTION_STATEMENT;
    }
}

int evtInstructionAt(std::span<const EvtInstruction> instructions, int step) {
    auto pos = std::ranges::find(instructions, step, &EvtInstruction::step);
    return pos == instructions.end() ? END : pos - instructions.begin();
}

std::vector<int> evtSuccessors(std::span<const EvtInstruction> instructions, int index, EvtRunMode mode) {
    const EvtInstruction &ir = instructions[index];
    int next = evtInstructionAt(instructions, ir.step + 1);

    switch (evtInstructionKind(ir, mode)) {
    case EVT_INSTRUCTION_STATEMENT:
    case EVT_INSTRUCTION_NOP:
        return {next};
    case EVT_INSTRUCTION_EXIT:
        return {END};
    case EVT_INSTRUCTION_JUMP:
        return {evtInstructionAt(instructions, ir.target_step)};
    case EVT_INSTRUCTION_CONDITION:
        return {next, evtInstructionAt(instructions, ir.target_step)};
    case EVT_INSTRUCTION_RANDOM_JUMP: {
        std::vector<int> result;
        for (int i = 0; i < ir.data.random_goto_descr.random_goto_len; i++)
            result.push_back(evtInstructionAt(instructions, ir.data.random_goto_descr.random_goto[i]));
        return result;
    }
    }

    assert(false);
    return {};
}

EvtFlowGraph buildEvtFlowGraph(std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode) {
    EvtFlowGraph result;
    result.blocks.resize(instructions.size()); // A block for each instruction at first.
    for (size_t i = 0; i < instructions.size(); i++) {
        EvtBlock &block = result.blocks[i];
        block.successors = evtSuccessors(instructions, i, mode);

        EvtInstructionKind kind = evtInstructionKind(instructions[i], mode);
        if (kind == EVT_INSTRUCTION_STATEMENT) {
            block.statements.push_back(i);
        } else if (kind == EVT_INSTRUCTION_CONDITION || kind == EVT_INSTRUCTION_RANDOM_JUMP) {
            block.exit = kind;
            block.selector = i;
        }
    }

    skipEmptyBlocks(result.blocks, entry);
    flattenConditions(result.blocks);
    sortBlocks(result.blocks, entry);
    joinChains(result);
    sortBlocks(result.blocks, result.blocks.empty() ? END : 0);
    return result;
}

std::vector<int> entryCounts(const EvtFlowGraph &graph) {
    std::vector<int> result(graph.blocks.size());
    if (!result.empty())
        result[0] = 1;
    for (const EvtBlock &block : graph.blocks) {
        std::vector<int> successors = block.successors;
        std::ranges::sort(successors);
        auto repeats = std::ranges::unique(successors);
        successors.erase(repeats.begin(), repeats.end());
        for (int successor : successors)
            if (successor != END)
                result[successor]++;
    }
    return result;
}

std::vector<int> immediateDominators(const EvtFlowGraph &graph) {
    size_t size = graph.blocks.size();
    std::vector<int> result(size, END); // `END` until a block gets its dominator.
    if (size == 0)
        return result;
    result[0] = 0;

    std::vector<std::vector<int>> predecessors(size);
    for (size_t block = 0; block < size; block++)
        for (int successor : graph.blocks[block].successors)
            if (successor != END)
                predecessors[successor].push_back(block);

    // In reverse postorder a dominator has a lower index than what it dominates, so two candidates meet by walking up
    // from whichever is higher.
    auto meet = [&](int l, int r) {
        while (l != r) {
            if (l > r) {
                l = result[l];
            } else {
                r = result[r];
            }
        }
        return l;
    };

    for (bool isChanged = true; isChanged;) {
        isChanged = false;
        for (size_t block = 1; block < size; block++) {
            int dominator = END;
            for (int predecessor : predecessors[block])
                if (result[predecessor] != END)
                    dominator = dominator == END ? predecessor : meet(predecessor, dominator);
            if (result[block] != dominator) {
                result[block] = dominator;
                isChanged = true;
            }
        }
    }
    return result;
}
