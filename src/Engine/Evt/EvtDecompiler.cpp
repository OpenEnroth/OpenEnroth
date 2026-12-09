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

static constexpr int NONE = LuaIr::NONE;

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
    int lower(const EvtIrNode &body) {
        assert(body.children.empty() || body.children.back().kind != EVT_IR_RETURN);

        int result = _lua.block();
        if (_mode == EVT_RUN_TOPIC_CHECK) // The variables go first, because Lua has no goto into the scope of a variable.
            _lua.append(result, _lua.local("visible", _lua.boolean(true)));
        if (hasRandom(body))
            _lua.append(result, _lua.local("i"));
        lowerStatements(body, result);
        if (_mode == EVT_RUN_TOPIC_CHECK)
            _lua.append(result, _lua.result(_lua.name("visible")));
        return result;
    }

 private:
    int lowerBlock(const EvtIrNode &block) {
        int result = _lua.block();
        lowerStatements(block, result);
        return result;
    }

    /**
     * @param block                     Block to lower.
     * @param result                    Block of the Lua tree to add its statements to.
     */
    void lowerStatements(const EvtIrNode &block, int result) {
        for (size_t i = 0; i < block.children.size(); i++) {
            const EvtIrNode &statement = block.children[i];
            switch (statement.kind) {
            case EVT_IR_CALL:
                _lua.append(result, lowerCall(_instructions[statement.instruction]));
                break;
            case EVT_IR_IF: {
                int condition = lowerCondition(_instructions[statement.instruction]);
                if (statement.isNegated)
                    condition = _lua.negation(condition);
                int otherwise = statement.children[1].children.empty() ? NONE : lowerBlock(statement.children[1]);
                _lua.append(result, _lua.branch(condition, lowerBlock(statement.children[0]), otherwise));
                break;
            }
            case EVT_IR_RANDOM:
                lowerRandom(statement, result);
                break;
            case EVT_IR_LABEL:
                _lua.append(result, _lua.label(labelName(statement.instruction)));
                break;
            case EVT_IR_GOTO:
                _lua.append(result, _lua.jump(labelName(statement.instruction)));
                break;
            case EVT_IR_RETURN: {
                int exit = _lua.result(_mode == EVT_RUN_TOPIC_CHECK ? _lua.name("visible") : NONE);
                if (i + 1 != block.children.size()) { // Lua takes a `return` only as the last statement of a block.
                    int inner = _lua.block();
                    _lua.append(inner, exit);
                    exit = _lua.scope(inner);
                }
                _lua.append(result, exit);
                break;
            }
            case EVT_IR_BLOCK:
                assert(false);
                break;
            }
        }
    }

    /**
     * @param random                    A random jump.
     * @param result                    Block of the Lua tree to add its statements to.
     */
    void lowerRandom(const EvtIrNode &random, int result) {
        int count = random.armIndices.size();
        int roll = _lua.binary(LUA_IR_MODULO, _lua.call(_lua.path({"Game", "Rand"})), _lua.number(count));
        _lua.append(result, _lua.assignment(_lua.name("i"), roll));

        bool hasEmptyArm = std::ranges::any_of(random.children, [](const EvtIrNode &arm) { return arm.children.empty(); });
        int last = NONE; // The if of the arm before, which the next arm goes under as an `elseif` or an `else`.
        for (size_t arm = 0; arm < random.children.size(); arm++) {
            if (random.children[arm].children.empty())
                continue;

            int block = lowerBlock(random.children[arm]);
            if (last != NONE && arm + 1 == random.children.size() && !hasEmptyArm) {
                _lua.append(last, block); // Every number that is left picks the last arm.
                break;
            }

            int condition = NONE;
            for (int number = 0; number < count; number++) {
                if (random.armIndices[number] != arm)
                    continue;

                int isPicked = _lua.binary(LUA_IR_EQUAL, _lua.name("i"), _lua.number(number));
                condition = condition == NONE ? isPicked : _lua.binary(LUA_IR_OR, condition, isPicked);
            }

            int branch = _lua.branch(condition, block);
            _lua.append(last == NONE ? result : last, branch);
            last = branch;
        }
    }

    /**
     * @param ir                        Instruction that a call statement runs.
     * @return                          The statement.
     */
    int lowerCall(const EvtInstruction &ir) {
        if (ir.opcode == EVENT_SetCanShowDialogItem)
            return _lua.assignment(_lua.name("visible"), _lua.boolean(ir.data.can_show_npc_dialogue));
        return lowerCondition(ir);
    }

    /**
     * @param ir                        Instruction to call, which can be a condition.
     * @return                          The call.
     */
    int lowerCondition(const EvtInstruction &ir) {
        int result = NONE;
        switch (ir.opcode) {
        case EVENT_OnCanShowDialogItemCmp: // A topic check tries the variable on every character, and so does a `Cmp` for the whole party.
            result = _lua.call(_lua.path({"evt", "All", "Cmp"}));
            ir.addScriptArguments(_lua, result);
            return result;
        case EVENT_CanShowTopic_IsActorKilled:
            result = _lua.call(_lua.path({"evt", "CheckMonstersKilled"}));
            ir.addScriptArguments(_lua, result);
            return result;
        default:
            return ir.scriptCall(_lua);
        }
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
static void addTimerArguments(LuaIr &lua, int call, const EvtInstruction &ir) {
    const auto &timer = ir.data.timer_descr;
    auto times = [&](double count, std::string_view unit) {
        return lua.binary(LUA_IR_MULTIPLY, lua.number(count), lua.path({"const", unit}));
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
        lua.append(call, lua.path({"const", "Year"}));
        return;
    case EVT_TIMER_MONTHLY:
        lua.append(call, lua.path({"const", "Month"}));
        return;
    case EVT_TIMER_WEEKLY:
        lua.append(call, lua.path({"const", "Week"}));
        return;
    case EVT_TIMER_DAILY:
        break;
    }

    int start = NONE; // Time of day.
    std::pair<int, std::string_view> parts[] = {{timer.daily_start_hour, "Hour"}, {timer.daily_start_minute, "Minute"}, {timer.daily_start_second, "Second"}};
    for (auto [count, unit] : parts) {
        if (count == 0)
            continue;

        int part = times(count, unit);
        start = start == NONE ? part : lua.binary(LUA_IR_ADD, start, part);
    }

    lua.append(call, lua.path({"const", "Day"}));
    lua.append(call, start == NONE ? lua.number(0) : start);
    if (ir.opcode == EVENT_OnTimer)
        lua.append(call, lua.boolean(false));
}

/**
 * Adds the hint and the functions of an event to a script.
 *
 * @param[in,out] lua                   Tree that holds the script.
 * @param script                        Block to add the statements to.
 * @param program                       The evt file.
 * @param eventId                       Event to decompile.
 * @param source                        Which evt file it is.
 */
static void decompileEvent(LuaIr &lua, int script, const EvtProgram &program, int eventId, EvtSource source) {
    const std::vector<EvtInstruction> &instructions = program.function(eventId);
    int start = evtInstructionAt(instructions, 0);
    auto event = [&](std::string_view table) {
        return lua.index(lua.path({"evt", table}), lua.number(eventId));
    };

    if (source == EVT_SOURCE_MAP) {
        if (HouseId houseId = program.hintHouseId(eventId); houseId != HOUSE_INVALID) {
            lua.append(script, lua.assignment(event("house"), lua.number(std::to_underlying(houseId))));
        } else if (std::optional<int> textId = program.hintTextId(eventId)) {
            lua.append(script, lua.assignment(event("hint"), lua.index(lua.path({"evt", "str"}), lua.number(*textId))));
        }
    }

    if (source == EVT_SOURCE_GLOBAL) {
        EvtIrNode body = structureFunction(instructions, start, EVT_RUN_TOPIC_CHECK);
        if (!body.children.empty())
            lua.append(script, lua.assignment(event("CanShowTopic"), lua.function(FunctionLowering(lua, instructions, EVT_RUN_TOPIC_CHECK).lower(body))));
    }

    if (!program.isHintOnly(eventId)) {
        EvtIrNode body = structureFunction(instructions, start, EVT_RUN_EVENT);
        int function = lua.function(FunctionLowering(lua, instructions, EVT_RUN_EVENT).lower(body));
        lua.append(script, lua.assignment(event(source == EVT_SOURCE_GLOBAL ? "global" : "map"), function)); // Even when it's empty. Only an event that doesn't exist shows "Nothing here".
    }

    if (source != EVT_SOURCE_MAP)
        return; // The engine looks for timers and map triggers in the events of a map only.

    for (const EvtInstruction &ir : instructions) {
        if (ir.opcode != EVENT_OnMapReload && ir.opcode != EVENT_OnMapLeave && ir.opcode != EVENT_OnTimer && ir.opcode != EVENT_OnLongTimer)
            continue;

        EvtIrNode body = structureFunction(instructions, evtInstructionAt(instructions, ir.step + 1), EVT_RUN_EVENT);
        if (body.children.empty())
            continue;

        int block = FunctionLowering(lua, instructions, EVT_RUN_EVENT).lower(body);
        if (ir.opcode == EVENT_OnMapReload) {
            lua.append(script, lua.namedFunction(lua.path({"events", "LoadMap"}), block));
        } else if (ir.opcode == EVENT_OnMapLeave) {
            lua.append(script, lua.namedFunction(lua.path({"events", "LeaveMap"}), block));
        } else {
            int call = lua.call(lua.name(timerFunction(ir)), {lua.function(block)});
            addTimerArguments(lua, call, ir);
            lua.append(script, call);
        }
    }
}

std::string decompileEvt(const EvtProgram &program, EvtSource source, std::span<const std::string> strings) {
    LuaIr lua;
    int script = lua.block();

    if (!std::ranges::all_of(strings, [](const std::string &string) { return string.empty(); })) {
        int texts = lua.multilineTable();
        for (size_t i = 0; i < strings.size(); i++)
            if (!strings[i].empty())
                lua.append(texts, lua.field(lua.number(i), lua.string(strings[i])));
        lua.append(script, lua.local("TXT", lua.call(lua.name("Localize"), {texts})));
        lua.append(script, lua.call(lua.path({"table", "copy"}), {lua.name("TXT"), lua.path({"evt", "str"}), lua.boolean(true)}));
        lua.append(script, lua.blankLine());
    }
    lua.append(script, lua.assignment(lua.path({"Game", source == EVT_SOURCE_GLOBAL ? "GlobalEvtLines" : "MapEvtLines", "Count"}), lua.number(0)));
    lua.append(script, lua.blankLine());

    for (int eventId : program.eventIds()) {
        int last = lua.node(script).lastChild;
        decompileEvent(lua, script, program, eventId, source);
        if (lua.node(script).lastChild != last)
            lua.append(script, lua.blankLine());
    }
    return lua.toString(script);
}
