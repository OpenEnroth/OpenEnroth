#pragma once

#include <span>
#include <vector>

#include "Engine/Evt/EvtInstruction.h"

/**
 * What an event is run for.
 */
enum class EvtRunMode {
    EVT_RUN_EVENT,       // To do what the event does.
    EVT_RUN_TOPIC_CHECK, // To decide whether an NPC offers the topic of the event. Only the `CanShowTopic` commands do something then.
};
using enum EvtRunMode;

/**
 * What an instruction is to the control flow of its event.
 */
enum class EvtInstructionKind {
    EVT_INSTRUCTION_STATEMENT,   // Does something, then the next step runs.
    EVT_INSTRUCTION_NOP,         // Does nothing, and the next step runs.
    EVT_INSTRUCTION_EXIT,        // Ends the event.
    EVT_INSTRUCTION_JUMP,        // The target step runs next.
    EVT_INSTRUCTION_CONDITION,   // The target step runs next if the condition holds, and the next step if it fails.
    EVT_INSTRUCTION_RANDOM_JUMP, // One of the target steps runs next.
};
using enum EvtInstructionKind;

/**
 * Instructions of an event that always run together, one after another.
 */
struct EvtBlock {
    std::vector<int> statements; // Instructions that the block runs, in order.
    EvtInstructionKind exit = EVT_INSTRUCTION_JUMP; // How the next block is picked. A jump, a condition or a random jump.
    int selector = -1; // The condition or the random jump that picks the next block, -1 if `exit` is a jump.
    std::vector<int> successors; // Blocks that can run next. One for a jump. Two different ones for a condition, for when it fails
                                 // and when it holds. One for each target of a random jump, and those can repeat.
};

/**
 * Control flow of an event from one of its entry points. Instructions are indices into the instructions of the event,
 * and blocks are indices into `blocks`. `END` stands for the end of the event wherever one of the two is expected.
 */
struct EvtFlowGraph {
    static constexpr int END = -1;

    std::vector<EvtBlock> blocks; // In reverse postorder, so the entry is first. Empty if the event does nothing.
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
 *                                      `EvtBlock::successors`.
 */
std::vector<int> evtSuccessors(std::span<const EvtInstruction> instructions, int index, EvtRunMode mode);

/**
 * @param instructions                  Instructions of an event.
 * @param entry                         Instruction that the event is entered at, or `EvtFlowGraph::END`.
 * @param mode                          What the event is run for.
 * @return                              Control flow of the event from the entry. It has no blocks that the entry
 *                                      doesn't lead to and no blocks that only pass control on.
 */
EvtFlowGraph buildEvtFlowGraph(std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode);

/**
 * @param graph                         Graph to look at.
 * @return                              For each block, how many blocks lead to it. Entering the event counts as one
 *                                      more for the first block.
 */
std::vector<int> entryCounts(const EvtFlowGraph &graph);

/**
 * @param graph                         Graph to look at.
 * @return                              For each block, the closest block that every path from the entry to it goes
 *                                      through. The entry gets itself.
 */
std::vector<int> immediateDominators(const EvtFlowGraph &graph);
