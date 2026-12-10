#include <initializer_list>
#include <string>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/EvtDecompiler.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtProgram.h"

#include "Utility/String/Format.h"

static EvtInstruction instruction(EvtOpcode opcode, int step) {
    EvtInstruction result(opcode);
    result.step = step;
    return result;
}

static EvtInstruction compare(int step, int questBit, int target) {
    EvtInstruction result = instruction(EVENT_Compare, step);
    result.data.variable_descr = {VAR_QBits_QuestsDone, questBit};
    result.target_step = target;
    return result;
}

static EvtInstruction addGold(int step, int gold) {
    EvtInstruction result = instruction(EVENT_Add, step);
    result.data.variable_descr = {VAR_FixedGold, gold};
    return result;
}

static EvtInstruction jump(int step, int target) {
    EvtInstruction result = instruction(EVENT_Jmp, step);
    result.target_step = target;
    return result;
}

static EvtInstruction randomJump(int step, std::initializer_list<int> targets) {
    EvtInstruction result = instruction(EVENT_RandomGoTo, step);
    for (int target : targets)
        result.data.random_goto_descr.random_goto[result.data.random_goto_descr.random_goto_len++] = target;
    return result;
}

static EvtInstruction timer(EvtOpcode opcode, decltype(EvtInstruction::data.timer_descr) fields) {
    EvtInstruction result = instruction(opcode, 0);
    result.data.timer_descr = fields;
    return result;
}

static EvtInstruction topicCompare(int step, int questBit, int target) {
    EvtInstruction result = instruction(EVENT_OnCanShowDialogItemCmp, step);
    result.data.variable_descr = {VAR_QBits_QuestsDone, questBit};
    result.target_step = target;
    return result;
}

static EvtInstruction showTopic(int step, bool isShown) {
    EvtInstruction result = instruction(EVENT_SetCanShowDialogItem, step);
    result.data.can_show_npc_dialogue = isShown;
    return result;
}

static EvtProgram program(int eventId, std::initializer_list<EvtInstruction> instructions) {
    EvtProgram result;
    for (const EvtInstruction &ir : instructions)
        result.add(eventId, ir);
    return result;
}

static std::string timerScript(std::string_view function, std::string_view arguments) {
    return fmt::format("Game.MapEvtLines.Count = 0\n"
                       "\n"
                       "evt.map[1] = function()\n"
                       "end\n"
                       "{}(function()\n"
                       "    evt.Add(\"Gold\", 1)\n"
                       "end, {})\n"
                       "\n", function, arguments);
}

UNIT_TEST(EvtDecompiler, If) {
    // A condition that jumps over a few instructions should become an if around them.
    EvtProgram events = program(1, {
        compare(0, 1, 3),
        addGold(1, 1),
        addGold(2, 2),
        instruction(EVENT_Exit, 3),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    if not evt.Cmp(\"QBits\", 1) then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "        evt.Add(\"Gold\", 2)\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, ConditionWithOneWay) {
    // A condition that jumps to the step that runs after it anyway should become a call.
    EvtProgram events = program(1, {
        compare(0, 1, 1),
        addGold(1, 1),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    evt.Cmp(\"QBits\", 1)\n"
              "    evt.Add(\"Gold\", 1)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, IfElse) {
    // Two ways out of a condition that meet again should become an if with an else, with what they meet at after it.
    EvtInstruction door = instruction(EVENT_ChangeDoorState, 4);
    door.data.door_descr = {5, DOOR_ACTION_TRIGGER};
    EvtProgram events = program(1, {
        compare(0, 1, 3),
        addGold(1, 1),
        jump(2, 4),
        addGold(3, 2),
        door,
        instruction(EVENT_Exit, 5),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    if evt.Cmp(\"QBits\", 1) then\n"
              "        evt.Add(\"Gold\", 2)\n"
              "    else\n"
              "        evt.Add(\"Gold\", 1)\n"
              "    end\n"
              "    evt.SetDoorState{Id = 5, State = 2}\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Return) {
    // An Exit that isn't the end of the function should become a return.
    EvtProgram events = program(1, {
        compare(0, 1, 4),
        compare(1, 2, 3),
        instruction(EVENT_Exit, 2),
        addGold(3, 1),
        addGold(4, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    if not evt.Cmp(\"QBits\", 1) then\n"
              "        if evt.Cmp(\"QBits\", 2) then\n"
              "            evt.Add(\"Gold\", 1)\n"
              "        else\n"
              "            return\n"
              "        end\n"
              "    end\n"
              "    evt.Add(\"Gold\", 2)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Goto) {
    // Code that several jumps lead to should go after the condition that all of them are under. A jump that can't fall
    // into it should become a goto, and an Exit before a label should become a return in a block of its own.
    EvtProgram events = program(1, {
        compare(0, 1, 3),
        compare(1, 2, 5),
        jump(2, 7),
        compare(3, 3, 5),
        jump(4, 7),
        addGold(5, 1),
        instruction(EVENT_Exit, 6),
        addGold(7, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    if evt.Cmp(\"QBits\", 1) then\n"
              "        if evt.Cmp(\"QBits\", 3) then\n"
              "            goto _5\n"
              "        end\n"
              "    else\n"
              "        if evt.Cmp(\"QBits\", 2) then\n"
              "            goto _5\n"
              "        end\n"
              "    end\n"
              "    evt.Add(\"Gold\", 2)\n"
              "    do return end\n"
              "::_5::\n"
              "    evt.Add(\"Gold\", 1)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, GotoInsideIf) {
    // Code that several jumps lead to should stay inside the if that all of them are in, with its label there too.
    EvtProgram events = program(1, {
        compare(0, 9, 9),
        compare(1, 1, 4),
        compare(2, 2, 6),
        jump(3, 8),
        compare(4, 3, 6),
        jump(5, 8),
        addGold(6, 1),
        instruction(EVENT_Exit, 7),
        addGold(8, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    if not evt.Cmp(\"QBits\", 9) then\n"
              "        if evt.Cmp(\"QBits\", 1) then\n"
              "            if evt.Cmp(\"QBits\", 3) then\n"
              "                goto _6\n"
              "            end\n"
              "        else\n"
              "            if evt.Cmp(\"QBits\", 2) then\n"
              "                goto _6\n"
              "            end\n"
              "        end\n"
              "        evt.Add(\"Gold\", 2)\n"
              "        do return end\n"
              "    ::_6::\n"
              "        evt.Add(\"Gold\", 1)\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Loop) {
    // A jump back should become a goto to a label above it. The label should be named after the step that the jump
    // leads to, which is not where that step's instruction sits in the event.
    EvtProgram events = program(1, {
        jump(0, 5),
        compare(5, 1, 7),
        instruction(EVENT_Exit, 6),
        addGold(7, 1),
        jump(8, 5),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "::_5::\n"
              "    if evt.Cmp(\"QBits\", 1) then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "        goto _5\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, EmptyLoop) {
    // A loop of nothing but jumps should become one label and a goto to it, whichever of its jumps it's entered at.
    EvtProgram events = program(1, {
        compare(0, 1, 2),
        jump(1, 2),
        jump(2, 1),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    evt.Cmp(\"QBits\", 1)\n"
              "::_1::\n"
              "    goto _1\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RandomJump) {
    // A RandomGoTo should become a random number and a chain of ifs with a branch for each of its targets, the last of
    // them an else.
    EvtProgram events = program(1, {
        randomJump(0, {1, 3, 5}),
        addGold(1, 1),
        instruction(EVENT_Exit, 2),
        addGold(3, 2),
        instruction(EVENT_Exit, 4),
        addGold(5, 3),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    local i\n"
              "    i = Game.Rand() % 3\n"
              "    if i == 0 then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "    elseif i == 1 then\n"
              "        evt.Add(\"Gold\", 2)\n"
              "    else\n"
              "        evt.Add(\"Gold\", 3)\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RandomJumpRepeatedTarget) {
    // Targets of a RandomGoTo that are the same step should share an if.
    EvtProgram events = program(1, {
        randomJump(0, {1, 3, 1}),
        addGold(1, 1),
        instruction(EVENT_Exit, 2),
        addGold(3, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    local i\n"
              "    i = Game.Rand() % 3\n"
              "    if i == 0 or i == 2 then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "    else\n"
              "        evt.Add(\"Gold\", 2)\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RandomJumpIntoSharedCode) {
    // A target of a RandomGoTo that other code runs into should go after the ifs, and its own if should be left out.
    EvtProgram events = program(1, {
        randomJump(0, {1, 2}),
        addGold(1, 1),
        addGold(2, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    local i\n"
              "    i = Game.Rand() % 2\n"
              "    if i == 0 then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "    end\n"
              "    evt.Add(\"Gold\", 2)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RandomJumpPastCode) {
    // A target of a RandomGoTo that the other targets run into should get no if. With a number left for doing nothing,
    // the last if should be an elseif and not an else.
    EvtProgram events = program(1, {
        randomJump(0, {5, 1, 3}),
        addGold(1, 1),
        jump(2, 5),
        addGold(3, 2),
        jump(4, 5),
        addGold(5, 3),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    local i\n"
              "    i = Game.Rand() % 3\n"
              "    if i == 1 then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "    elseif i == 2 then\n"
              "        evt.Add(\"Gold\", 2)\n"
              "    end\n"
              "    evt.Add(\"Gold\", 3)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RandomJumpOneTarget) {
    // A RandomGoTo with one target should get an if for its one number. An else can't stand alone.
    EvtProgram events = program(1, {
        randomJump(0, {2}),
        addGold(1, 1),
        addGold(2, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    local i\n"
              "    i = Game.Rand() % 1\n"
              "    if i == 0 then\n"
              "        evt.Add(\"Gold\", 2)\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RandomJumpNowhere) {
    // A RandomGoTo whose targets all end the event should become a roll alone.
    EvtProgram events = program(1, {
        randomJump(0, {5, 6}),
        addGold(1, 1),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    local i\n"
              "    i = Game.Rand() % 2\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RandomJumpInsideIf) {
    // A RandomGoTo inside an if should get its variable too, declared at the top of the function.
    EvtProgram events = program(1, {
        compare(0, 1, 4),
        randomJump(1, {2, 3}),
        addGold(2, 1),
        addGold(3, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    local i\n"
              "    if not evt.Cmp(\"QBits\", 1) then\n"
              "        i = Game.Rand() % 2\n"
              "        if i == 0 then\n"
              "            evt.Add(\"Gold\", 1)\n"
              "        end\n"
              "        evt.Add(\"Gold\", 2)\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, DeadCode) {
    // Instructions that nothing leads to should be left out, and a jump to a step that isn't there should end the
    // event.
    EvtProgram events = program(1, {
        compare(0, 1, 9),
        addGold(1, 1),
        instruction(EVENT_Exit, 2),
        addGold(3, 2),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    if not evt.Cmp(\"QBits\", 1) then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "    end\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, RepeatedStep) {
    // Of the instructions that share a step only the first should run.
    EvtProgram events = program(1, {
        addGold(0, 1),
        addGold(0, 2),
        addGold(1, 3),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    evt.Add(\"Gold\", 1)\n"
              "    evt.Add(\"Gold\", 3)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Empty) {
    // An event that does nothing should still get a function.
    EvtProgram events = program(1, {instruction(EVENT_Exit, 0)});

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, EventZero) {
    // An event with id 0 should be left out, the engine never runs one.
    EvtProgram events = program(0, {addGold(0, 1)});
    events.add(1, addGold(0, 2));

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "    evt.Add(\"Gold\", 2)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Triggers) {
    // What follows a timer or a map trigger should become a handler of its own, and running into a trigger should end
    // the event. A trigger with nothing to do after it should get no handler.
    EvtInstruction everyone = instruction(EVENT_ForPartyMember, 1);
    everyone.who = CHOOSE_PARTY;
    EvtProgram events;
    for (const EvtInstruction &ir : {instruction(EVENT_OnMapReload, 0), addGold(1, 1), instruction(EVENT_OnMapLeave, 2), addGold(3, 2)})
        events.add(1, ir);
    for (const EvtInstruction &ir : {timer(EVENT_OnTimer, {.alt_halfmin_interval = 5}), everyone, addGold(2, 3)})
        events.add(2, ir);
    for (const EvtInstruction &ir : {instruction(EVENT_OnMapReload, 0), instruction(EVENT_Exit, 1)})
        events.add(3, ir);

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "end\n"
              "function events.LoadMap()\n"
              "    evt.Add(\"Gold\", 1)\n"
              "end\n"
              "function events.LeaveMap()\n"
              "    evt.Add(\"Gold\", 2)\n"
              "end\n"
              "\n"
              "evt.map[2] = function()\n"
              "end\n"
              "Timer(function()\n"
              "    evt.ForPlayer(\"All\")\n"
              "    evt.Add(\"Gold\", 3)\n"
              "end, 2.5*const.Minute)\n"
              "\n"
              "evt.map[3] = function()\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, GlobalTriggers) {
    // An event of global.evt should get no hint and no handlers, the engine looks for those in the events of a map. It
    // should get its function even if a hint is all that it has.
    EvtInstruction lever = instruction(EVENT_MouseOver, 0);
    lever.data.text_id = 1;
    EvtProgram events;
    for (const EvtInstruction &ir : {lever, timer(EVENT_OnTimer, {.alt_halfmin_interval = 5}), addGold(1, 1)})
        events.add(1, ir);
    events.add(2, lever);

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_GLOBAL, {}),
              "Game.GlobalEvtLines.Count = 0\n"
              "\n"
              "evt.global[1] = function()\n"
              "end\n"
              "\n"
              "evt.global[2] = function()\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Timers) {
    // An OnTimer should become a Timer and an OnLongTimer a RefillTimer, except that an interval should make a Timer
    // out of either. A daily timer should get its time of day, and a daily Timer a false after it.
    auto script = [](const EvtInstruction &ir) {
        return decompileEvt(program(1, {ir, addGold(1, 1)}), EVT_SOURCE_MAP, {});
    };

    EXPECT_EQ(script(timer(EVENT_OnTimer, {.alt_halfmin_interval = 2})), timerScript("Timer", "1*const.Minute"));
    EXPECT_EQ(script(timer(EVENT_OnTimer, {.alt_halfmin_interval = 5})), timerScript("Timer", "2.5*const.Minute"));
    EXPECT_EQ(script(timer(EVENT_OnLongTimer, {.alt_halfmin_interval = 240})), timerScript("Timer", "2*const.Hour"));
    EXPECT_EQ(script(timer(EVENT_OnTimer, {.is_weekly = true})), timerScript("Timer", "const.Week"));
    EXPECT_EQ(script(timer(EVENT_OnLongTimer, {.is_monthly = true})), timerScript("RefillTimer", "const.Month"));
    EXPECT_EQ(script(timer(EVENT_OnTimer, {.is_yearly = true})), timerScript("Timer", "const.Year"));
    EXPECT_EQ(script(timer(EVENT_OnTimer, {})), timerScript("Timer", "const.Day, 0, false"));
    EXPECT_EQ(script(timer(EVENT_OnTimer, {.daily_start_hour = 9})), timerScript("Timer", "const.Day, 9*const.Hour, false"));
    EXPECT_EQ(script(timer(EVENT_OnLongTimer, {})), timerScript("RefillTimer", "const.Day, 0"));
    EXPECT_EQ(script(timer(EVENT_OnLongTimer, {.daily_start_hour = 9, .daily_start_minute = 30, .daily_start_second = 1})),
              timerScript("RefillTimer", "const.Day, 9*const.Hour + 30*const.Minute + 1*const.Second"));
}

UNIT_TEST(EvtDecompiler, Topic) {
    // A topic's event should become two functions. One decides whether the topic is offered, out of the CanShowTopic
    // commands alone, and the other is the event without them. An event without such commands should get only the
    // second one.
    EvtProgram events = program(1, {
        topicCompare(0, 1, 3),
        addGold(1, 5),
        showTopic(2, false),
        instruction(EVENT_EndCanShowDialogItem, 3),
        showTopic(4, true),
        addGold(5, 1),
    });
    events.add(2, addGold(0, 2));

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_GLOBAL, {}),
              "Game.GlobalEvtLines.Count = 0\n"
              "\n"
              "evt.CanShowTopic[1] = function()\n"
              "    local visible = true\n"
              "    if not evt.All.Cmp(\"QBits\", 1) then\n"
              "        visible = false\n"
              "    end\n"
              "    return visible\n"
              "end\n"
              "evt.global[1] = function()\n"
              "    evt.Add(\"Gold\", 5)\n"
              "    evt.Add(\"Gold\", 1)\n"
              "end\n"
              "\n"
              "evt.global[2] = function()\n"
              "    evt.Add(\"Gold\", 2)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, TopicKillCheck) {
    // A topic's check of killed monsters should become a call of the plain check.
    EvtInstruction check = instruction(EVENT_CanShowTopic_IsActorKilled, 0);
    check.data.actor_descr.policy = KILL_CHECK_GROUPID;
    check.data.actor_descr.param = 7;
    check.target_step = 2;
    EvtProgram events = program(1, {check, showTopic(1, false)});

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_GLOBAL, {}),
              "Game.GlobalEvtLines.Count = 0\n"
              "\n"
              "evt.CanShowTopic[1] = function()\n"
              "    local visible = true\n"
              "    if not evt.CheckMonstersKilled{CheckType = 1, Id = 7, Count = 0} then\n"
              "        visible = false\n"
              "    end\n"
              "    return visible\n"
              "end\n"
              "evt.global[1] = function()\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, TopicReturn) {
    // An Exit in the middle of a topic check should return what the check has decided so far.
    EvtProgram events = program(1, {
        topicCompare(0, 1, 4),
        topicCompare(1, 2, 3),
        instruction(EVENT_Exit, 2),
        showTopic(3, false),
        showTopic(4, true),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_GLOBAL, {}),
              "Game.GlobalEvtLines.Count = 0\n"
              "\n"
              "evt.CanShowTopic[1] = function()\n"
              "    local visible = true\n"
              "    if not evt.All.Cmp(\"QBits\", 1) then\n"
              "        if evt.All.Cmp(\"QBits\", 2) then\n"
              "            visible = false\n"
              "        else\n"
              "            return visible\n"
              "        end\n"
              "    end\n"
              "    visible = true\n"
              "    return visible\n"
              "end\n"
              "evt.global[1] = function()\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Hints) {
    // A hint should be taken from the map's strings, or from the house if the event enters one. An event that only
    // shows a hint should get no function.
    EvtInstruction lever = instruction(EVENT_MouseOver, 0);
    lever.data.text_id = 2;
    EvtInstruction house = instruction(EVENT_SpeakInHouse, 0);
    house.data.house_id = HOUSE_WEAPON_SHOP_EMERALD_ISLAND;
    EvtProgram events;
    for (const EvtInstruction &ir : {lever, addGold(0, 1)})
        events.add(1, ir);
    for (const EvtInstruction &ir : {lever, instruction(EVENT_Exit, 0)})
        events.add(2, ir);
    for (const EvtInstruction &ir : {lever, house})
        events.add(3, ir);

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, std::vector<std::string>({"", "", "Lever \"A\"\n"})),
              "local TXT = Localize{\n"
              "    [2] = \"Lever \\\"A\\\"\\n\",\n"
              "}\n"
              "table.copy(TXT, evt.str, true)\n"
              "\n"
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.hint[1] = evt.str[2]\n"
              "evt.map[1] = function()\n"
              "    evt.Add(\"Gold\", 1)\n"
              "end\n"
              "\n"
              "evt.hint[2] = evt.str[2]\n"
              "\n"
              "evt.house[3] = 1\n"
              "evt.map[3] = function()\n"
              "    evt.EnterHouse(1)\n"
              "end\n"
              "\n");
}
