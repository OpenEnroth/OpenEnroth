#include <initializer_list>
#include <string>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/EvtDecompiler.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtProgram.h"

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

static EvtInstruction timer(EvtOpcode opcode, int step, int hour, int halfMinutes) {
    EvtInstruction result = instruction(opcode, step);
    result.data.timer_descr.daily_start_hour = hour;
    result.data.timer_descr.alt_halfmin_interval = halfMinutes;
    return result;
}

static EvtProgram program(int eventId, std::initializer_list<EvtInstruction> instructions) {
    EvtProgram result;
    for (const EvtInstruction &ir : instructions)
        result.add(eventId, ir);
    return result;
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

UNIT_TEST(EvtDecompiler, Loop) {
    // A jump back should become a goto to a label above it.
    EvtProgram events = program(1, {
        compare(0, 1, 2),
        instruction(EVENT_Exit, 1),
        addGold(2, 1),
        jump(3, 0),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, {}),
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.map[1] = function()\n"
              "::_0::\n"
              "    if evt.Cmp(\"QBits\", 1) then\n"
              "        evt.Add(\"Gold\", 1)\n"
              "        goto _0\n"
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
    // A RandomGoTo should become a random number and an if for each of its targets.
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

UNIT_TEST(EvtDecompiler, Triggers) {
    // What follows a timer or a map trigger should become a handler of its own, and running into a trigger should end
    // the event.
    EvtInstruction everyone = instruction(EVENT_ForPartyMember, 1);
    everyone.who = CHOOSE_PARTY;
    EvtProgram events;
    for (const EvtInstruction &ir : {instruction(EVENT_OnMapReload, 0), addGold(1, 1), instruction(EVENT_OnMapLeave, 2), addGold(3, 2)})
        events.add(1, ir);
    for (const EvtInstruction &ir : {timer(EVENT_OnTimer, 0, 0, 5), everyone, addGold(2, 3)})
        events.add(2, ir);
    for (const EvtInstruction &ir : {timer(EVENT_OnLongTimer, 0, 9, 0), addGold(1, 4)})
        events.add(3, ir);
    for (const EvtInstruction &ir : {timer(EVENT_OnTimer, 0, 9, 0), addGold(1, 5)})
        events.add(4, ir);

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
              "RefillTimer(function()\n"
              "    evt.Add(\"Gold\", 4)\n"
              "end, const.Day, 9*const.Hour)\n"
              "\n"
              "evt.map[4] = function()\n"
              "end\n"
              "Timer(function()\n"
              "    evt.Add(\"Gold\", 5)\n"
              "end, const.Day, 9*const.Hour, false)\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Topic) {
    // A topic's event should become two functions. One decides whether the topic is offered, out of the CanShowTopic
    // commands alone, and the other is the event without them.
    EvtInstruction check = instruction(EVENT_OnCanShowDialogItemCmp, 0);
    check.data.variable_descr = {VAR_QBits_QuestsDone, 1};
    check.target_step = 2;
    EvtInstruction hide = instruction(EVENT_SetCanShowDialogItem, 1);
    hide.data.can_show_npc_dialogue = 0;
    EvtProgram events = program(1, {
        check,
        hide,
        instruction(EVENT_EndCanShowDialogItem, 2),
        addGold(3, 1),
    });

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_GLOBAL, {}),
              "Game.GlobalEvtLines.Count = 0\n"
              "\n"
              "evt.CanShowTopic[1] = function()\n"
              "    local visible = true\n"
              "    if not evt.Cmp(\"QBits\", 1) then\n"
              "        visible = false\n"
              "    end\n"
              "    return visible\n"
              "end\n"
              "evt.global[1] = function()\n"
              "    evt.Add(\"Gold\", 1)\n"
              "end\n"
              "\n");
}

UNIT_TEST(EvtDecompiler, Hints) {
    // A hint should be taken from the map's strings, or from the house if the event enters one. An event that only
    // shows a hint should get no function.
    EvtInstruction lever = instruction(EVENT_MouseOver, 0);
    lever.data.text_id = 1;
    EvtInstruction house = instruction(EVENT_SpeakInHouse, 0);
    house.data.house_id = HOUSE_WEAPON_SHOP_EMERALD_ISLAND;
    EvtProgram events;
    for (const EvtInstruction &ir : {lever, addGold(0, 1)})
        events.add(1, ir);
    for (const EvtInstruction &ir : {lever, instruction(EVENT_Exit, 0)})
        events.add(2, ir);
    for (const EvtInstruction &ir : {lever, house})
        events.add(3, ir);

    EXPECT_EQ(decompileEvt(events, EVT_SOURCE_MAP, std::vector<std::string>({"", "Lever \"A\"\n"})),
              "local TXT = Localize{\n"
              "    [1] = \"Lever \\\"A\\\"\\n\",\n"
              "}\n"
              "table.copy(TXT, evt.str, true)\n"
              "\n"
              "Game.MapEvtLines.Count = 0\n"
              "\n"
              "evt.hint[1] = evt.str[1]\n"
              "evt.map[1] = function()\n"
              "    evt.Add(\"Gold\", 1)\n"
              "end\n"
              "\n"
              "evt.hint[2] = evt.str[1]\n"
              "\n"
              "evt.house[3] = 1\n"
              "evt.map[3] = function()\n"
              "    evt.EnterHouse(1)\n"
              "end\n"
              "\n");
}
