#pragma once

#include <span>
#include <vector>

#include "Engine/Evt/EvtInstruction.h"

/**
 * What an event is run for.
 */
enum class EvtRunMode {
    EVT_RUN_EVENT,       // To do what the event does.
    EVT_RUN_TOPIC_CHECK, // To decide whether an NPC offers the topic of the event. Only the `CanShowTopic` commands and `Exit` do something then.
};
using enum EvtRunMode;

/**
 * What an instruction is to the control flow of its event.
 */
enum class EvtInstructionKind {
    EVT_INSTRUCTION_ACTION,      // Does something, then the next step runs, unless what it did ended the event.
    EVT_INSTRUCTION_NOP,         // Does nothing, and the next step runs.
    EVT_INSTRUCTION_EXIT,        // Ends the event.
    EVT_INSTRUCTION_JUMP,        // The target step runs next.
    EVT_INSTRUCTION_CONDITION,   // The target step runs next if the condition holds, and the next step if it fails.
    EVT_INSTRUCTION_RANDOM_JUMP, // One of the target steps runs next.
};
using enum EvtInstructionKind;

/**
 * What a node of a flow graph does with its instruction.
 */
enum class EvtFlowNodeKind {
    EVT_FLOW_NODE_ACTION,      // Runs it. A condition can be run this way too, and what it finds is then dropped.
    EVT_FLOW_NODE_CONDITION,   // Checks it. The first successor runs next if the condition fails and the second if it holds, and the two differ.
    EVT_FLOW_NODE_RANDOM_JUMP, // Picks a successor at random. There's one for each target of the random jump, and those can repeat.
    EVT_FLOW_NODE_PASS,        // Nothing. A graph only keeps such a node for a loop that never runs an instruction, and the node then leads to itself.
};
using enum EvtFlowNodeKind;

/**
 * An instruction of an event, together with what can run after it.
 */
struct EvtFlowNode {
    int instruction = -1;
    EvtFlowNodeKind kind = EVT_FLOW_NODE_PASS;
    std::vector<int> successors; // Nodes that can run next. There's one, unless the kind says otherwise.
};

/**
 * Control flow of an event from one of its entry points. Instructions are indices into the instructions of the event,
 * and nodes are indices into `nodes`. `END` stands for the end of the event wherever one of the two is expected.
 */
struct EvtFlowGraph {
    static constexpr int END = -1;

    std::vector<EvtFlowNode> nodes; // In reverse postorder, so the entry is first. Empty if the event does nothing.
};

/**
 * @param ir                            Instruction to look at.
 * @param mode                          What its event is run for.
 * @return                              What the instruction is to the control flow of the event.
 */
EvtInstructionKind evtInstructionKind(const EvtInstruction &ir, EvtRunMode mode);

/**
 * @param instructions                  Instructions of an event.
 * @param step                          Step to look for.
 * @return                              Instruction that runs at the step, `EvtFlowGraph::END` if there is none. When
 *                                      several instructions have the step, it's the first of them.
 */
int evtInstructionAt(std::span<const EvtInstruction> instructions, int step);

/**
 * @param instructions                  Instructions of an event.
 * @param index                         Instruction to look at.
 * @param mode                          What the event is run for.
 * @return                              Instructions that can run right after it, in the order of
 *                                      `EvtFlowNode::successors`.
 */
std::vector<int> evtSuccessors(std::span<const EvtInstruction> instructions, int index, EvtRunMode mode);

/**
 * @param instructions                  Instructions of an event.
 * @param entry                         Instruction that the event is entered at, or `EvtFlowGraph::END`.
 * @param mode                          What the event is run for.
 * @return                              Control flow of the event from the entry, without the nodes that the entry
 *                                      doesn't lead to.
 */
EvtFlowGraph buildEvtFlowGraph(std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode);

/**
 * @param graph                         Graph to look at.
 * @return                              For each node, how many nodes lead to it. Entering the event counts as one
 *                                      more for the first node.
 */
std::vector<int> entryCounts(const EvtFlowGraph &graph);

/**
 * @param graph                         Graph to look at.
 * @return                              For each node, the closest node that every path from the entry to it goes
 *                                      through. The entry gets itself.
 */
std::vector<int> immediateDominators(const EvtFlowGraph &graph);
