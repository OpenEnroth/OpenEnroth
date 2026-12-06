#pragma once

#include <vector>

#include "Engine/Evt/EvtContext.h"
#include "Engine/Evt/EvtContinuation.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Objects/MonsterEnums.h"

#include "Library/Geometry/Vec.h"

class Character;

/**
 * What an instruction tells the interpreter to do next.
 */
enum class EvtFlowType {
    EVT_FLOW_NEXT,  // Go on with the next step.
    EVT_FLOW_JUMP,  // Go on with the step in `EvtFlow::target`.
    EVT_FLOW_STOP,  // End the event.
    EVT_FLOW_YIELD, // The event pauses here, and the dialogue it opened resumes it at the next step if the player goes on.
};
using enum EvtFlowType;

/**
 * Where an event goes after one of its instructions ran.
 */
struct EvtFlow {
    EvtFlowType type = EVT_FLOW_NEXT;
    int target = 0; // Step to go on with, for `EVT_FLOW_JUMP`.
};

// TODO(captainurist): split the state of a running event (context, instructions, step, target character, transition,
//                     topic result) from the interpretation of an instruction, and drop isValid() for
//                     EvtProgram::hasEvent().
class EvtInterpreter {
 public:
     /**
      * @param context                  Event to run, and what it runs for.
      */
     void prepare(EvtContext context);

     /**
      * @param startStep                Step to start from.
      * @return                         Whether the event started a map transition. If it did, the caller has to
      *                                 run the map's leave events.
      */
     [[nodiscard]] EvtTransition execute(int startStep);

     /**
      * Runs only the commands that decide whether an NPC's scripted topic is listed, `OnCanShowDialogItemCmp`,
      * `SetCanShowDialogItem` and `EndCanShowDialogItem`, and skips the rest.
      *
      * @return                         Whether the topic is listed. A script that never decides lists it.
      */
     [[nodiscard]] bool canShowTopic();

     /**
      * @return                         Whether the event exists, even if it has no instructions.
      */
     [[nodiscard]] bool isValid();

     /**
      * @param ir                       Instruction to run.
      * @return                         Where the event goes after this instruction.
      */
     [[nodiscard]] EvtFlow executeInstruction(EvtInstruction ir);

 private:
     /**
      * @param step                     Step to run.
      * @return                         Step to run next, or -1 when the event is done.
      */
     [[nodiscard]] int executeStep(int step);

     /**
      * @param step                     Step to check.
      * @return                         Step to check next, or -1 once the script has decided.
      */
     [[nodiscard]] int checkTopicStep(int step);

     /**
      * @param step                     Step to resume from.
      * @return                         Continuation for the dialogue the current instruction opens.
      */
     [[nodiscard]] EvtContinuation continuation(int step) const;

     /**
      * Logs an error naming the event and step when the command's value is out of range for its variable.
      *
      * @param ir                       A compare, set, add or subtract command.
      * @return                         Whether the value is in range.
      */
     [[nodiscard]] bool validateVariableValue(const EvtInstruction &ir) const;

     /**
      * @param who                      Characters that a command targets.
      * @return                         `who`, with `CHOOSE_ACTIVE` replaced by the context's acting character when
      *                                 it has one.
      */
     [[nodiscard]] EvtTargetCharacter resolveTarget(EvtTargetCharacter who) const;

     /**
      * @return                         Character that `CHOOSE_ACTIVE` stands for, or `nullptr` when the context has no
      *                                 acting character and nobody is active.
      */
     [[nodiscard]] Character *actingCharacter() const;

     /**
      * @param step                     Step to look up.
      * @return                         Instruction at that step, or `nullptr` if the event has none.
      */
     [[nodiscard]] const EvtInstruction *instructionAt(int step) const;

 private:
     EvtContext _context;
     bool _isValid = false;
     std::vector<EvtInstruction> _instructions;
     bool _canShowTopic = true;
     EvtTransition _transition = EVT_TRANSITION_NONE;
     EvtTargetCharacter _who = CHOOSE_PARTY;
};

/**
 * @offset 0x448CF4
 *
 * Spawns monsters of one of the current map's encounters at `pos`, turned to face the party. Spawns nothing while
 * `GetAlertStatus()` is true.
 *
 * @param encounterIndex                Index into the current map's `MapData::encounters`.
 * @param tier                          Tier of the monsters, `MONSTER_TIER_INVALID` to roll a tier for each monster.
 * @param countOverride                 Number of monsters before `spawn_count_multiplier` applies, -1 for no override.
 * @param pos                           Where to spawn the monsters.
 * @param group                         Actor group of the monsters.
 * @param uniqueNameIndex               Index into `MonsterStats::uniqueNames`, 0 for the monsters' own name.
 */
void spawnMonsters(int encounterIndex, MonsterTier tier, int countOverride, Vec3f pos, int group, int uniqueNameIndex);
