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
    EVT_IR_ACTION, // Runs its instruction. A condition can be run this way too, and what it finds is then dropped.
    EVT_IR_IF,     // Its children are a condition, the block that runs if it holds, and then there can be the block that runs if it doesn't.
    EVT_IR_RANDOM, // Rolls a number for its instruction, a random jump, and runs the child that the number picks. Its children are blocks.
    EVT_IR_LABEL,  // A place to go to. The step of its instruction names it.
    EVT_IR_GOTO,   // Goes to the label that the step of its instruction names.
    EVT_IR_RETURN, // Ends the event.
    EVT_IR_CHECK,  // A condition. It holds if its instruction, which is a condition, jumps.
    EVT_IR_NOT,    // A condition. It holds if its child, which is a condition, doesn't.
};
using enum EvtIrKind;

/**
 * A node of the tree that an event is structured into, between its flow graph and its script. Each kind of node is
 * written into the script in one way. Instructions are indices into the instructions of the event.
 */
struct EvtIrNode {
    EvtIrKind kind = EVT_IR_BLOCK;
    int instruction = -1;
    std::vector<int> armIndices; // For a random jump, the child that each number picks, -1 if it picks none.
    std::vector<EvtIrNode> children;
    bool isLastArmElse = false; // For a random jump, whether its last child is written as an else. Every number picks a child then.
};

/**
 * @param graph                         Graph to turn into a tree.
 * @return                              A block that does what the graph does. A jump is a goto in it only where
 *                                      several nodes lead to one and control can't fall into it from all of them. An
 *                                      if in it has something to do when its condition holds, and a random jump has
 *                                      no empty children.
 */
EvtIrNode structureEvtFlowGraph(const EvtFlowGraph &graph);

/**
 * @param block                         Block to check.
 * @param instructions                  Instructions of the event that the block comes from.
 * @param entry                         Instruction that the event is entered at, or `EvtFlowGraph::END`.
 * @param mode                          What the event is run for.
 * @return                              Whether the block runs the same instructions in the same order as the event
 *                                      does from the entry, whichever way its conditions and random jumps go. Each
 *                                      node in it must be of a kind that its instruction can turn into, and hold what
 *                                      its kind takes. Each goto must lead to a label that Lua lets it see, which is
 *                                      one in its own block or in a block around it. No label can repeat, and the
 *                                      instruction that names a label must be the first of its step.
 */
bool runsLikeEvent(const EvtIrNode &block, std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode);
