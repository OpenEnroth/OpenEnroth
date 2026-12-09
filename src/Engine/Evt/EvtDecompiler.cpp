#include "EvtDecompiler.h"

#include <algorithm>
#include <cassert>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Evt/EvtFlowGraph.h"
#include "Engine/Evt/EvtIr.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Evt/LuaIr.h"

#include "Utility/String/Format.h"

static bool hasRandom(const EvtIrNode &node) {
    return node.kind == EVT_IR_RANDOM || std::ranges::any_of(node.children, hasRandom);
}

namespace {

/**
 * Lowers the evt tree of one function to a Lua tree.
 */
class FunctionLowering {
 public:
    FunctionLowering(LuaIr &lua, std::span<const EvtInstruction> instructions, EvtRunMode mode) : _lua(lua), _instructions(instructions), _mode(mode) {}

    /**
     * @param body                      Block that is the whole function.
     * @return                          The block of the function in the Lua tree.
     */
    LuaIrRef lower(const EvtIrNode &body) {
        LuaIrRef result = _lua.makeBlock();
        if (_mode == EVT_RUN_TOPIC_CHECK) // The variables go first, because Lua has no goto into the scope of a variable.
            _lua.append(result, _lua.makeLocal("visible", _lua.makeBoolean(true)));
        if (hasRandom(body))
            _lua.append(result, _lua.makeLocal("i"));
        lowerStatements(body, result);
        if (_mode == EVT_RUN_TOPIC_CHECK)
            _lua.append(result, _lua.makeReturn(_lua.makeName("visible")));
        return result;
    }

 private:
    LuaIrRef lowerBlock(const EvtIrNode &block) {
        LuaIrRef result = _lua.makeBlock();
        lowerStatements(block, result);
        return result;
    }

    /**
     * @param block                     Block to lower.
     * @param result                    Block of the Lua tree to add its statements to.
     */
    void lowerStatements(const EvtIrNode &block, LuaIrRef result) {
        for (const EvtIrNode &statement : block.children) {
            switch (statement.kind) {
            case EVT_IR_ACTION:
                _lua.append(result, lowerAction(_instructions[statement.instruction]));
                break;
            case EVT_IR_IF:
                _lua.append(result, lowerIf(statement));
                break;
            case EVT_IR_RANDOM:
                lowerRandom(statement, result);
                break;
            case EVT_IR_LABEL:
                _lua.append(result, _lua.makeLabel(labelName(statement.instruction)));
                break;
            case EVT_IR_GOTO:
                _lua.append(result, _lua.makeGoto(labelName(statement.instruction)));
                break;
            case EVT_IR_RETURN:
                _lua.append(result, _lua.makeReturn(_mode == EVT_RUN_TOPIC_CHECK ? _lua.makeName("visible") : LUA_IR_REF_NONE));
                break;
            case EVT_IR_BLOCK:
                assert(false);
                break;
            }
        }
    }

    LuaIrRef lowerIf(const EvtIrNode &branch) {
        const EvtIrNode &holds = branch.children[0];
        const EvtIrNode &fails = branch.children[1];
        LuaIrRef condition = lowerCall(_instructions[branch.instruction]);

        if (holds.children.empty()) // Then there's nothing for a `then`, and the if is written the other way around.
            return _lua.makeIf(_lua.makeNot(condition), lowerBlock(fails));
        return _lua.makeIf(condition, lowerBlock(holds), fails.children.empty() ? LUA_IR_REF_NONE : lowerBlock(fails));
    }

    /**
     * @param random                    A random jump.
     * @param result                    Block of the Lua tree to add its statements to.
     */
    void lowerRandom(const EvtIrNode &random, LuaIrRef result) {
        int count = random.armIndices.size();
        LuaIrRef roll = _lua.makeBinary(LUA_IR_MODULO, _lua.makeCall(_lua.makePath({"Game", "Rand"})), _lua.makeNumber(count));
        _lua.append(result, _lua.makeAssignment(_lua.makeName("i"), roll));

        // The arms become a chain of ifs, which is put together from its end.
        bool hasEmptyArm = std::ranges::any_of(random.children, [](const EvtIrNode &arm) { return arm.children.empty(); });
        LuaIrRef chain = LUA_IR_REF_NONE;
        for (int arm = random.children.size() - 1; arm >= 0; arm--) {
            if (random.children[arm].children.empty())
                continue;

            LuaIrRef block = lowerBlock(random.children[arm]);
            if (chain == LUA_IR_REF_NONE && arm != 0 && !hasEmptyArm) {
                chain = block; // Every number that the arms before it leave picks the last arm, so it's an `else`.
                continue;
            }

            LuaIrRef condition = LUA_IR_REF_NONE;
            for (int number = 0; number < count; number++) {
                if (random.armIndices[number] != arm)
                    continue;

                LuaIrRef isPicked = _lua.makeBinary(LUA_IR_EQUAL, _lua.makeName("i"), _lua.makeNumber(number));
                condition = condition == LUA_IR_REF_NONE ? isPicked : _lua.makeBinary(LUA_IR_OR, condition, isPicked);
            }
            chain = _lua.makeIf(condition, block, chain);
        }
        if (chain != LUA_IR_REF_NONE)
            _lua.append(result, chain);
    }

    LuaIrRef lowerAction(const EvtInstruction &ir) {
        if (ir.opcode == EVENT_SetCanShowDialogItem)
            return _lua.makeAssignment(_lua.makeName("visible"), _lua.makeBoolean(ir.data.can_show_npc_dialogue));
        return lowerCall(ir);
    }

    /**
     * @param ir                        Instruction to run, or to check if it's a condition.
     * @return                          The call that does it.
     */
    LuaIrRef lowerCall(const EvtInstruction &ir) {
        LuaIrRef result = LUA_IR_REF_NONE;
        switch (ir.opcode) {
        case EVENT_OnCanShowDialogItemCmp: // A topic check tries the variable on every character, and so does a `Cmp` for the whole party.
            result = _lua.makeCall(_lua.makePath({"evt", "All", "Cmp"}));
            break;
        case EVENT_CanShowTopic_IsActorKilled: // MMExtension has no function for the kill check of a topic, its decompiler prints the plain one.
            result = _lua.makeCall(_lua.makePath({"evt", "CheckMonstersKilled"}));
            break;
        default:
            return ir.scriptCall(_lua);
        }
        ir.addScriptArguments(_lua, result);
        return result;
    }

    std::string labelName(int instruction) const {
        return fmt::format("_{}", _instructions[instruction].step);
    }

 private:
    LuaIr &_lua;
    std::span<const EvtInstruction> _instructions;
    EvtRunMode _mode;
};

} // namespace

/**
 * @param instructions                  Instructions of an event.
 * @param entry                         Instruction that the event is entered at, or `EvtFlowGraph::END`.
 * @param mode                          What the event is run for.
 * @return                              A block that does what the event does from the entry.
 */
static EvtIrNode structureFunction(std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode) {
    EvtIrNode result = structureEvtFlowGraph(buildEvtFlowGraph(instructions, entry, mode));
    assert(runsLikeEvent(result, instructions, entry, mode));
    return result;
}

/**
 * @param ir                            An `OnTimer` or an `OnLongTimer`.
 * @return                              MMExtension's function that sets the timer up.
 */
static std::string_view timerFunction(const EvtInstruction &ir) {
    // MMExtension's decompiler makes a timer with an interval a `Timer`, whichever of the two commands it is.
    return ir.opcode == EVENT_OnTimer || ir.timerType() == EVT_TIMER_INTERVAL ? "Timer" : "RefillTimer";
}

/**
 * Adds what follows the handler in the call that sets a timer up, as MMExtension's decompiler prints it. A daily
 * `RefillTimer` gets its time of day on top of that, which that decompiler leaves out.
 *
 * @param[in,out] lua                   Tree that holds the call.
 * @param call                          Call to add the arguments to.
 * @param ir                            An `OnTimer` or an `OnLongTimer`.
 */
static void addTimerArguments(LuaIr &lua, LuaIrRef call, const EvtInstruction &ir) {
    const auto &timer = ir.data.timer_descr;
    auto times = [&](double count, std::string_view unit) {
        return lua.makeBinary(LUA_IR_MULTIPLY, lua.makeNumber(count), lua.makePath({"const", unit}));
    };

    switch (ir.timerType()) {
    case EVT_TIMER_INTERVAL:
        if (timer.alt_halfmin_interval % 120 == 0) {
            lua.append(call, times(timer.alt_halfmin_interval / 120, "Hour"));
        } else {
            lua.append(call, times(timer.alt_halfmin_interval / 2.0, "Minute"));
        }
        return;
    case EVT_TIMER_YEARLY:
        lua.append(call, lua.makePath({"const", "Year"}));
        return;
    case EVT_TIMER_MONTHLY:
        lua.append(call, lua.makePath({"const", "Month"}));
        return;
    case EVT_TIMER_WEEKLY:
        lua.append(call, lua.makePath({"const", "Week"}));
        return;
    case EVT_TIMER_DAILY:
        break;
    }

    LuaIrRef start = LUA_IR_REF_NONE; // Time of day.
    std::pair<int, std::string_view> parts[] = {{timer.daily_start_hour, "Hour"}, {timer.daily_start_minute, "Minute"}, {timer.daily_start_second, "Second"}};
    for (auto [count, unit] : parts) {
        if (count == 0)
            continue;

        LuaIrRef part = times(count, unit);
        start = start == LUA_IR_REF_NONE ? part : lua.makeBinary(LUA_IR_ADD, start, part);
    }

    lua.append(call, lua.makePath({"const", "Day"}));
    lua.append(call, start == LUA_IR_REF_NONE ? lua.makeNumber(0) : start);
    if (ir.opcode == EVENT_OnTimer)
        lua.append(call, lua.makeBoolean(false));
}

/**
 * @param[in,out] lua                   Tree that holds the script.
 * @param script                        Block to add the hint and the functions of an event to.
 * @param program                       The evt file.
 * @param eventId                       Event to decompile.
 * @param source                        Which evt file it is.
 * @return                              Whether anything was added.
 */
static bool decompileEvent(LuaIr &lua, LuaIrRef script, const EvtProgram &program, int eventId, EvtSource source) {
    const std::vector<EvtInstruction> &instructions = program.function(eventId);
    int start = evtInstructionAt(instructions, 0);
    bool result = false;
    auto add = [&](LuaIrRef statement) {
        lua.append(script, statement);
        result = true;
    };
    auto event = [&](std::string_view table) {
        return lua.makeIndex(lua.makePath({"evt", table}), lua.makeNumber(eventId));
    };

    if (source == EVT_SOURCE_MAP) {
        if (HouseId houseId = program.hintHouseId(eventId); houseId != HOUSE_INVALID) {
            add(lua.makeAssignment(event("house"), lua.makeNumber(std::to_underlying(houseId))));
        } else if (std::optional<int> textId = program.hintTextId(eventId)) {
            add(lua.makeAssignment(event("hint"), lua.makeIndex(lua.makePath({"evt", "str"}), lua.makeNumber(*textId))));
        }
    }

    if (source == EVT_SOURCE_GLOBAL) {
        EvtIrNode body = structureFunction(instructions, start, EVT_RUN_TOPIC_CHECK);
        if (!body.children.empty())
            add(lua.makeAssignment(event("CanShowTopic"), lua.makeFunction(FunctionLowering(lua, instructions, EVT_RUN_TOPIC_CHECK).lower(body))));
    }

    if (!program.isHintOnly(eventId)) {
        EvtIrNode body = structureFunction(instructions, start, EVT_RUN_EVENT);
        LuaIrRef function = lua.makeFunction(FunctionLowering(lua, instructions, EVT_RUN_EVENT).lower(body));
        add(lua.makeAssignment(event(source == EVT_SOURCE_GLOBAL ? "global" : "map"), function)); // Even when it's empty. Only an event that doesn't exist shows "Nothing here".
    }

    if (source != EVT_SOURCE_MAP)
        return result; // The engine looks for timers and map triggers in the events of a map only.

    for (const EvtInstruction &ir : instructions) {
        if (ir.opcode != EVENT_OnMapReload && ir.opcode != EVENT_OnMapLeave && ir.opcode != EVENT_OnTimer && ir.opcode != EVENT_OnLongTimer)
            continue;

        EvtIrNode body = structureFunction(instructions, evtInstructionAt(instructions, ir.step + 1), EVT_RUN_EVENT);
        if (body.children.empty())
            continue;

        LuaIrRef handler = lua.makeFunction(FunctionLowering(lua, instructions, EVT_RUN_EVENT).lower(body));
        if (ir.opcode == EVENT_OnMapReload) {
            add(lua.makeAssignment(lua.makePath({"events", "LoadMap"}), handler));
        } else if (ir.opcode == EVENT_OnMapLeave) {
            add(lua.makeAssignment(lua.makePath({"events", "LeaveMap"}), handler));
        } else {
            LuaIrRef call = lua.makeCall(lua.makeName(timerFunction(ir)), {handler});
            addTimerArguments(lua, call, ir);
            add(call);
        }
    }
    return result;
}

std::string decompileEvt(const EvtProgram &program, EvtSource source, std::span<const std::string> strings) {
    LuaIr lua;
    LuaIrRef script = lua.makeBlock();

    if (!std::ranges::all_of(strings, [](const std::string &string) { return string.empty(); })) {
        LuaIrRef texts = lua.makeMultilineTable();
        for (size_t i = 0; i < strings.size(); i++)
            if (!strings[i].empty())
                lua.append(texts, lua.makeField(lua.makeNumber(i), lua.makeString(strings[i])));
        lua.append(script, lua.makeLocal("TXT", lua.makeCall(lua.makeName("Localize"), {texts})));
        lua.append(script, lua.makeCall(lua.makePath({"table", "copy"}), {lua.makeName("TXT"), lua.makePath({"evt", "str"}), lua.makeBoolean(true)}));
        lua.append(script, lua.makeBlankLine());
    }
    lua.append(script, lua.makeAssignment(lua.makePath({"Game", source == EVT_SOURCE_GLOBAL ? "GlobalEvtLines" : "MapEvtLines", "Count"}), lua.makeNumber(0)));
    lua.append(script, lua.makeBlankLine());

    for (int eventId : program.eventIds()) {
        if (eventId == 0)
            continue; // The engine takes 0 for no event, and never runs what a file holds under it.

        if (decompileEvent(lua, script, program, eventId, source))
            lua.append(script, lua.makeBlankLine());
    }
    return lua.toString(script);
}
