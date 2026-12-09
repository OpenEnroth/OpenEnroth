#pragma once

#include <span>
#include <vector>

#include "Engine/Evt/EvtFlowGraph.h"
#include "Engine/Evt/EvtInstruction.h"

/**
 * What a node of an evt tree is.
 */
enum class EvtIrKind {
    EVT_IR_BLOCK,  // Its children, which are statements, run one after another.
    EVT_IR_CALL,   // Runs its instruction. A condition can be run this way too, and what it finds is then dropped.
    EVT_IR_IF,     // Checks its instruction and runs one of its two children, which are blocks. The first is for when the condition holds.
    EVT_IR_RANDOM, // Rolls a number for its instruction, a random jump, and runs one of its children, which are blocks.
    EVT_IR_LABEL,  // A place to go to. The step of its instruction names it.
    EVT_IR_GOTO,   // Goes to the label that the step of its instruction names.
    EVT_IR_RETURN, // Ends the event.
};
using enum EvtIrKind;

/**
 * A node of the tree that an event is structured into, between its flow graph and its script. Instructions are
 * indices into the instructions of the event.
 */
struct EvtIrNode {
    EvtIrKind kind = EVT_IR_BLOCK;
    int instruction = -1;
    bool isNegated = false; // For an if, whether its children are the other way around, so that the first is for when the condition fails.
    std::vector<int> armIndices; // For a random jump, the child that each number picks.
    std::vector<EvtIrNode> children;
};

/**
 * @param graph                         Graph to turn into a tree.
 * @return                              A block that does what the graph does. A jump is a goto in it only where
 *                                      several nodes lead to one and control can't fall into it from all of them.
 */
EvtIrNode structureEvtFlowGraph(const EvtFlowGraph &graph);

/**
 * @param block                         Block to check.
 * @param instructions                  Instructions of the event that the block comes from.
 * @param entry                         Instruction that the event is entered at, or `EvtFlowGraph::END`.
 * @param mode                          What the event is run for.
 * @return                              Whether the block runs the same instructions in the same order as the event
 *                                      does from the entry, whichever way its conditions and random jumps go. Each
 *                                      goto in it must lead to a label that Lua lets it see, which is one in its own
 *                                      block or in a block around it, and no label can repeat.
 */
bool runsLikeEvent(const EvtIrNode &block, std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode);
