#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Evt/EvtContext.h"
#include "Engine/Evt/EvtContinuation.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Objects/MonsterEnums.h"

#include "Library/Geometry/Vec.h"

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
      * Prepares to run the instructions of a scripted handler, one `executeInstruction` call at a time.
      *
      * @param context                  Event the handler runs as, with `scriptFrame` set.
      */
     void prepareHandler(EvtContext context);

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
      * Runs an instruction, unless it can't run in the loaded game, for example because it names an NPC, a chest or a
      * map that doesn't exist.
      *
      * @param ir                       Instruction to run.
      * @return                         Where the event goes after this instruction, or why it didn't run.
      */
     [[nodiscard]] std::expected<EvtFlow, std::string> executeInstruction(const EvtInstruction &ir);

     [[nodiscard]] const EvtContext &context() const {
         return _context;
     }

     /**
      * @param who                      Characters that the instructions that follow apply to, as `ForPartyMember` sets.
      */
     void setTargetCharacter(EvtTargetCharacter who) {
         _who = who;
     }

     /**
      * @return                         Whether the instructions run since the last call started a map transition.
      */
     [[nodiscard]] EvtTransition takeTransition() {
         return std::exchange(_transition, EVT_TRANSITION_NONE);
     }

 private:
     /**
      * @param ir                       Instruction to run. Has to pass `checkInstruction()`.
      * @return                         Where the event goes after this instruction.
      */
     [[nodiscard]] EvtFlow runCheckedInstruction(EvtInstruction ir);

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
      * Clears `duringMapLoad` for the rest of the event.
      *
      * @param step                     Step to resume from.
      * @return                         Continuation for the dialogue the current instruction opens.
      */
     [[nodiscard]] EvtContinuation continuation(int step);

     /**
      * Checks whether an instruction can run in the loaded game, for the event and the target character that are set.
      *
      * @param ir                       Instruction to check.
      * @return                         Nothing if it can run, or why it can't.
      */
     [[nodiscard]] std::expected<void, std::string> checkInstruction(const EvtInstruction &ir) const;

     /**
      * Logs that the event goes on without an instruction.
      *
      * @param ir                       Instruction that can't run.
      * @param reason                   Why it can't.
      */
     void logSkipped(const EvtInstruction &ir, std::string_view reason) const;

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
