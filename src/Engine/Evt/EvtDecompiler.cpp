#include "EvtDecompiler.h"

#include <algorithm>
#include <cassert>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Evt/EvtFlowGraph.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Evt/EvtStatement.h"
#include "Engine/Evt/LuaIr.h"

#include "Utility/String/Format.h"
#include "Utility/Overload.h"

static constexpr std::string_view INDENT = "    ";

namespace {

/**
 * Prints one function of a script.
 */
class FunctionPrinter {
 public:
    FunctionPrinter(std::span<const EvtInstruction> instructions, EvtRunMode mode) : _instructions(instructions), _mode(mode) {}

    /**
     * @param opening                   Line that opens the function.
     * @param closing                   Line that closes it.
     * @param body                      Statements of the function.
     * @return                          The function.
     */
    std::string print(std::string_view opening, std::string_view closing, std::span<const EvtStatement> body) {
        _body.clear();
        _usesRandom = false;
        printStatements(body, 1);

        std::string result = fmt::format("{}\n", opening);
        if (_mode == EVT_RUN_TOPIC_CHECK) // The variables go first, because Lua has no `goto` into the scope of a variable.
            result += fmt::format("{}local visible = true\n", INDENT);
        if (_usesRandom)
            result += fmt::format("{}local i\n", INDENT);
        result += _body;
        if (_mode == EVT_RUN_TOPIC_CHECK)
            result += fmt::format("{}return visible\n", INDENT);
        return result + fmt::format("{}\n", closing);
    }

 private:
    void printLine(int depth, std::string_view text) {
        for (int i = 0; i < depth; i++)
            _body += INDENT;
        _body += text;
        _body += '\n';
    }

    void printStatements(std::span<const EvtStatement> statements, int depth) {
        for (size_t i = 0; i < statements.size(); i++) {
            std::visit(overload(
                [&](const EvtCall &call) {
                    printLine(depth, callText(_instructions[call.instruction]));
                },
                [&](const EvtIf &branch) {
                    printLine(depth, fmt::format("if {}{} then", branch.isNegated ? "not " : "", callText(_instructions[branch.condition])));
                    printStatements(branch.then, depth + 1);
                    if (!branch.otherwise.empty()) {
                        printLine(depth, "else");
                        printStatements(branch.otherwise, depth + 1);
                    }
                    printLine(depth, "end");
                },
                [&](const EvtRandom &random) {
                    printRandom(random, depth);
                },
                [&](const EvtLabel &label) {
                    printLine(depth - 1, fmt::format("::{}::", labelName(label.instruction)));
                },
                [&](const EvtGoto &jump) {
                    printLine(depth, fmt::format("goto {}", labelName(jump.instruction)));
                },
                [&](const EvtReturn &) {
                    std::string_view text = _mode == EVT_RUN_TOPIC_CHECK ? "return visible" : "return";
                    bool isLast = i + 1 == statements.size(); // Lua takes a `return` only as the last statement of a block.
                    printLine(depth, isLast ? std::string(text) : fmt::format("do {} end", text));
                }
            ), statements[i].data);
        }
    }

    void printRandom(const EvtRandom &random, int depth) {
        _usesRandom = true;
        printLine(depth, fmt::format("i = Game.Rand() % {}", random.armIndices.size()));

        bool hasEmptyArm = std::ranges::any_of(random.arms, [](const std::vector<EvtStatement> &arm) { return arm.empty(); });
        bool isOpen = false;
        for (size_t arm = 0; arm < random.arms.size(); arm++) {
            if (random.arms[arm].empty())
                continue;

            std::string condition;
            for (size_t number = 0; number < random.armIndices.size(); number++)
                if (random.armIndices[number] == arm)
                    condition += fmt::format("{}i == {}", condition.empty() ? "" : " or ", number);

            if (!isOpen) {
                printLine(depth, fmt::format("if {} then", condition));
            } else if (arm + 1 == random.arms.size() && !hasEmptyArm) {
                printLine(depth, "else");
            } else {
                printLine(depth, fmt::format("elseif {} then", condition));
            }
            printStatements(random.arms[arm], depth + 1);
            isOpen = true;
        }
        if (isOpen)
            printLine(depth, "end");
    }

    /**
     * @param ir                        Instruction that a statement is made of.
     * @return                          The statement, or the condition if the instruction is one.
     */
    static std::string callText(const EvtInstruction &ir) {
        if (ir.opcode == EVENT_SetCanShowDialogItem)
            return fmt::format("visible = {}", ir.data.can_show_npc_dialogue ? "true" : "false");

        LuaIr lua;
        int call = LuaIr::NONE;
        if (ir.opcode == EVENT_OnCanShowDialogItemCmp) { // A topic check tries the variable on every character, and so does a `Cmp` for the whole party.
            call = lua.call(lua.path({"evt", "All", "Cmp"}));
            ir.addScriptArguments(lua, call);
        } else if (ir.opcode == EVENT_CanShowTopic_IsActorKilled) {
            call = lua.call(lua.path({"evt", "CheckMonstersKilled"}));
            ir.addScriptArguments(lua, call);
        } else {
            call = ir.scriptCall(lua);
        }
        return lua.toString(call);
    }

    std::string labelName(int instruction) const {
        return fmt::format("_{}", _instructions[instruction].step);
    }

 private:
    std::span<const EvtInstruction> _instructions;
    EvtRunMode _mode;
    std::string _body;
    bool _usesRandom = false;
};

} // namespace

/**
 * @param instructions                  Instructions of an event.
 * @param entry                         Instruction that the event is entered at, or `EvtFlowGraph::END`.
 * @param mode                          What the event is run for.
 * @return                              Statements that do what the event does from the entry.
 */
static std::vector<EvtStatement> decompileFunction(std::span<const EvtInstruction> instructions, int entry, EvtRunMode mode) {
    std::vector<EvtStatement> result = structureEvtFlowGraph(buildEvtFlowGraph(instructions, entry, mode));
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
 * @param ir                            An `OnTimer` or an `OnLongTimer`.
 * @return                              What follows the handler in the call that sets the timer up, as MMExtension's
 *                                      decompiler prints it. A daily `RefillTimer` gets its time of day on top of
 *                                      that, which that decompiler leaves out.
 */
static std::string timerArguments(const EvtInstruction &ir) {
    const auto &timer = ir.data.timer_descr;

    switch (ir.timerType()) {
    case EVT_TIMER_INTERVAL:
        if (timer.alt_halfmin_interval % 120 == 0)
            return fmt::format("{}*const.Hour", timer.alt_halfmin_interval / 120);
        return fmt::format("{}{}*const.Minute", timer.alt_halfmin_interval / 2, timer.alt_halfmin_interval % 2 ? ".5" : "");
    case EVT_TIMER_YEARLY:
        return "const.Year";
    case EVT_TIMER_MONTHLY:
        return "const.Month";
    case EVT_TIMER_WEEKLY:
        return "const.Week";
    case EVT_TIMER_DAILY:
        break;
    }

    std::string start; // Time of day.
    std::pair<int, std::string_view> parts[] = {
        {timer.daily_start_hour, "const.Hour"}, {timer.daily_start_minute, "const.Minute"}, {timer.daily_start_second, "const.Second"}
    };
    for (auto [count, unit] : parts)
        if (count != 0)
            start += fmt::format("{}{}*{}", start.empty() ? "" : " + ", count, unit);

    if (start.empty())
        start = "0";
    return ir.opcode == EVENT_OnTimer ? fmt::format("const.Day, {}, false", start) : fmt::format("const.Day, {}", start);
}

/**
 * @param program                       The evt file.
 * @param eventId                       Event to decompile.
 * @param source                        Which evt file it is.
 * @return                              The hint and the functions of the event.
 */
static std::string decompileEvent(const EvtProgram &program, int eventId, EvtSource source) {
    const std::vector<EvtInstruction> &instructions = program.function(eventId);
    int start = evtInstructionAt(instructions, 0);
    std::string result;

    if (source == EVT_SOURCE_MAP) {
        if (HouseId houseId = program.hintHouseId(eventId); houseId != HOUSE_INVALID) {
            result += fmt::format("evt.house[{}] = {}\n", eventId, std::to_underlying(houseId));
        } else if (std::optional<int> textId = program.hintTextId(eventId)) {
            result += fmt::format("evt.hint[{}] = evt.str[{}]\n", eventId, *textId);
        }
    }

    if (source == EVT_SOURCE_GLOBAL) {
        std::vector<EvtStatement> body = decompileFunction(instructions, start, EVT_RUN_TOPIC_CHECK);
        if (!body.empty())
            result += FunctionPrinter(instructions, EVT_RUN_TOPIC_CHECK).print(fmt::format("evt.CanShowTopic[{}] = function()", eventId), "end", body);
    }

    if (!program.isHintOnly(eventId)) {
        std::vector<EvtStatement> body = decompileFunction(instructions, start, EVT_RUN_EVENT);
        std::string opening = fmt::format("evt.{}[{}] = function()", source == EVT_SOURCE_GLOBAL ? "global" : "map", eventId);
        result += FunctionPrinter(instructions, EVT_RUN_EVENT).print(opening, "end", body); // Even with an empty body. The engine shows "Nothing here" only for an event that doesn't exist.
    }

    if (source != EVT_SOURCE_MAP)
        return result; // The engine looks for timers and map triggers in the events of a map only.

    for (const EvtInstruction &ir : instructions) {
        std::string opening;
        std::string closing = "end";
        switch (ir.opcode) {
        case EVENT_OnMapReload:
            opening = "function events.LoadMap()";
            break;
        case EVENT_OnMapLeave:
            opening = "function events.LeaveMap()";
            break;
        case EVENT_OnTimer:
        case EVENT_OnLongTimer:
            opening = fmt::format("{}(function()", timerFunction(ir));
            closing = fmt::format("end, {})", timerArguments(ir));
            break;
        default:
            continue;
        }

        std::vector<EvtStatement> body = decompileFunction(instructions, evtInstructionAt(instructions, ir.step + 1), EVT_RUN_EVENT);
        if (!body.empty())
            result += FunctionPrinter(instructions, EVT_RUN_EVENT).print(opening, closing, body);
    }

    return result;
}

std::string decompileEvt(const EvtProgram &program, EvtSource source, std::span<const std::string> strings) {
    std::string result;

    if (!std::ranges::all_of(strings, [](const std::string &string) { return string.empty(); })) {
        result += "local TXT = Localize{\n";
        for (size_t i = 0; i < strings.size(); i++)
            if (!strings[i].empty())
                result += fmt::format("{}[{}] = {},\n", INDENT, i, luaString(strings[i]));
        result += "}\ntable.copy(TXT, evt.str, true)\n\n";
    }
    result += fmt::format("Game.{}EvtLines.Count = 0\n\n", source == EVT_SOURCE_GLOBAL ? "Global" : "Map");

    for (int eventId : program.eventIds()) {
        std::string code = decompileEvent(program, eventId, source);
        if (!code.empty())
            result += code + "\n";
    }
    return result;
}
