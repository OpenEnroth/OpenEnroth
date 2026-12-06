#pragma once

#include <span>
#include <variant>
#include <vector>

#include "Engine/Evt/EvtFlowGraph.h"
#include "Engine/Evt/EvtInstruction.h"

struct EvtStatement;

/**
 * Runs an instruction. A condition can be run this way too, and what it finds is then dropped.
 */
struct EvtCall {
    int instruction = 0;
};

struct EvtIf {
    int condition = 0; // Instruction that is the condition.
    bool isNegated = false; // Whether `then` runs when the condition fails.
    std::vector<EvtStatement> then;
    std::vector<EvtStatement> otherwise;
};

/**
 * Runs one of its arms, picked by a random number.
 */
struct EvtRandom {
    int instruction = 0; // The random jump that this comes from.
    std::vector<int> armIndices; // For each number that can come up, the arm that it picks.
    std::vector<std::vector<EvtStatement>> arms;
};

struct EvtLabel {
    int instruction = 0; // Instruction whose step names the label.
};

struct EvtGoto {
    int instruction = 0; // Instruction whose step names the label to go to.
};

struct EvtReturn {};

/**
 * A statement of the script that an event turns into. Instructions are indices into the instructions of the event.
 */
struct EvtStatement {
    std::variant<EvtCall, EvtIf, EvtRandom, EvtLabel, EvtGoto, EvtReturn> data;
};

/**
 * Turns a flow graph into statements. A block that only one other block leads to goes right where that block jumps
 * to it. A block that several lead to goes after the statement of its immediate dominator, where each of them can
 * either fall into it or reach it with a `goto`.
 *
 * @param graph                         Graph to turn into statements.
 * @return                              Statements that do what the graph does.
 */
std::vector<EvtStatement> structureEvtFlowGraph(const EvtFlowGraph &graph);

/**
 * @param statements                    Statements to check.
 * @param instructions                  Instructions of the event that the statements come from.
 * @param entry                         Instruction that the event is entered at, or `EvtFlowGraph::END`.
 * @param mode                          What the event is run for.
 * @return                              Whether the statements run the same instructions in the same order as the
 *                                      event does from the entry, whichever way its conditions and random jumps go.
 */
bool runsLikeEvent(std::span<const EvtStatement> statements, std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode);
