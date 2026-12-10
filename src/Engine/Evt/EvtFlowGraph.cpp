#include "EvtFlowGraph.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <utility>
#include <vector>

#include "Engine/Evt/EvtInstructionFields.h"

static constexpr int END = EvtFlowGraph::END;

static bool hasJumpTarget(const EvtInstruction &ir) {
    bool result = false;
    visitEvtFields(ir, [&](auto, const char *, const auto *member, auto &&, auto &&) {
        result = result || static_cast<const void *>(member) == &ir.target_step;
    });
    return result;
}

/**
 * Makes every jump to a node that does nothing go to where that node leads.
 *
 * @param[in,out] nodes                 Nodes to change.
 * @param[in,out] entry                 Node that the event is entered at, or `END`.
 */
static void skipPassNodes(std::vector<EvtFlowNode> &nodes, int &entry) {
    auto destination = [&](int node) {
        std::vector<int> path;
        while (node != END && nodes[node].kind == EVT_FLOW_NODE_PASS && !std::ranges::contains(path, node)) {
            path.push_back(node);
            node = nodes[node].successors[0];
        }
        if (node == END || nodes[node].kind != EVT_FLOW_NODE_PASS)
            return node;

        // Nodes that do nothing form a loop here. Every way into the loop gets the same one of them.
        return std::ranges::min(std::ranges::subrange(std::ranges::find(path, node), path.end()));
    };

    std::vector<int> destinations;
    for (size_t node = 0; node < nodes.size(); node++)
        destinations.push_back(destination(node));

    if (entry != END)
        entry = destinations[entry];
    for (EvtFlowNode &node : nodes)
        for (int &successor : node.successors)
            if (successor != END)
                successor = destinations[successor];
}

/**
 * Turns each condition that leads to the same node either way into an action.
 *
 * @param[in,out] nodes                 Nodes to change.
 */
static void demoteOneWayConditions(std::vector<EvtFlowNode> &nodes) {
    for (EvtFlowNode &node : nodes) {
        if (node.kind == EVT_FLOW_NODE_CONDITION && node.successors[0] == node.successors[1]) {
            node.kind = EVT_FLOW_NODE_ACTION;
            node.successors.pop_back();
        }
    }
}

static void visitInPostorder(const std::vector<EvtFlowNode> &nodes, int node, std::vector<bool> &isVisited, std::vector<int> &order) {
    if (node == END || isVisited[node])
        return;

    isVisited[node] = true;
    for (int successor : nodes[node].successors | std::views::reverse) // So that what the node falls into gets the lower index.
        visitInPostorder(nodes, successor, isVisited, order);
    order.push_back(node);
}

/**
 * Drops the nodes that the entry doesn't lead to and puts the rest into reverse postorder.
 *
 * @param[in,out] nodes                 Nodes to sort.
 * @param entry                         Node that the event is entered at, or `END`.
 */
static void sortNodes(std::vector<EvtFlowNode> &nodes, int entry) {
    std::vector<int> order;
    std::vector<bool> isVisited(nodes.size());
    visitInPostorder(nodes, entry, isVisited, order);
    std::ranges::reverse(order);

    std::vector<int> newIndices(nodes.size(), END);
    for (size_t i = 0; i < order.size(); i++)
        newIndices[order[i]] = i;

    std::vector<EvtFlowNode> result;
    for (int node : order) {
        EvtFlowNode &sorted = result.emplace_back(std::move(nodes[node]));
        for (int &successor : sorted.successors)
            if (successor != END)
                successor = newIndices[successor];
    }
    nodes = std::move(result);
}

EvtInstructionKind evtInstructionKind(const EvtInstruction &ir, EvtRunMode mode) {
    if (mode == EVT_RUN_TOPIC_CHECK) {
        switch (ir.opcode) {
        case EVENT_Exit:
        case EVENT_EndCanShowDialogItem:
            return EVT_INSTRUCTION_EXIT;
        case EVENT_OnCanShowDialogItemCmp:
        case EVENT_CanShowTopic_IsActorKilled:
            return EVT_INSTRUCTION_CONDITION;
        case EVENT_SetCanShowDialogItem:
            return EVT_INSTRUCTION_ACTION;
        default:
            return EVT_INSTRUCTION_NOP;
        }
    }

    switch (ir.opcode) {
    case EVENT_Exit:
    case EVENT_OnTimer: // The interpreter ends an event that runs into a trigger. The trigger's own handler starts at the step after it.
    case EVENT_OnLongTimer:
    case EVENT_OnMapReload:
    case EVENT_OnMapLeave:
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
        assert(!hasJumpTarget(ir));
        return EVT_INSTRUCTION_ACTION;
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
    case EVT_INSTRUCTION_ACTION:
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
    for (size_t i = 0; i < instructions.size(); i++) { // A node for each instruction at first.
        EvtFlowNode &node = result.nodes.emplace_back();
        node.instruction = i;
        node.successors = evtSuccessors(instructions, i, mode);

        switch (evtInstructionKind(instructions[i], mode)) {
        case EVT_INSTRUCTION_ACTION:
            node.kind = EVT_FLOW_NODE_ACTION;
            break;
        case EVT_INSTRUCTION_CONDITION:
            node.kind = EVT_FLOW_NODE_CONDITION;
            break;
        case EVT_INSTRUCTION_RANDOM_JUMP:
            node.kind = EVT_FLOW_NODE_RANDOM_JUMP;
            break;
        case EVT_INSTRUCTION_NOP:
        case EVT_INSTRUCTION_EXIT:
        case EVT_INSTRUCTION_JUMP:
            node.kind = EVT_FLOW_NODE_PASS;
            break;
        }
    }

    skipPassNodes(result.nodes, entry);
    demoteOneWayConditions(result.nodes);
    sortNodes(result.nodes, entry);
    return result;
}

std::vector<int> entryCounts(const EvtFlowGraph &graph) {
    std::vector<int> result(graph.nodes.size());
    if (!result.empty())
        result[0] = 1;
    for (const EvtFlowNode &node : graph.nodes) {
        std::vector<int> successors = node.successors;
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
    size_t size = graph.nodes.size();
    std::vector<int> result(size, END); // `END` until a node gets its dominator.
    if (size == 0)
        return result;
    result[0] = 0;

    std::vector<std::vector<int>> predecessors(size);
    for (size_t node = 0; node < size; node++)
        for (int successor : graph.nodes[node].successors)
            if (successor != END)
                predecessors[successor].push_back(node);

    auto meet = [&](int l, int r) {
        // In reverse postorder a dominator has a lower index than what it dominates, so two candidates meet by walking
        // up from whichever is higher.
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
        for (size_t node = 1; node < size; node++) {
            int dominator = END;
            for (int predecessor : predecessors[node])
                if (result[predecessor] != END)
                    dominator = dominator == END ? predecessor : meet(predecessor, dominator);
            if (result[node] != dominator) {
                result[node] = dominator;
                isChanged = true;
            }
        }
    }

    for (int node = 1; node < std::ssize(result); node++)
        assert(result[node] != END && result[node] < node);
    return result;
}
