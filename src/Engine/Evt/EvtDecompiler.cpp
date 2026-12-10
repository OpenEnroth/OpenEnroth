#include "EvtDecompiler.h"

#include <algorithm>
#include <cassert>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Evt/EvtFlowGraph.h"
#include "Engine/Evt/EvtIr.h"
#include "Engine/Evt/EvtProgram.h"

#include "Utility/String/Format.h"

static constexpr std::string_view INDENT = "    ";

static bool hasRandom(const EvtIrNode &node) {
    return node.kind == EVT_IR_RANDOM || std::ranges::any_of(node.children, hasRandom);
}

namespace {

/**
 * Prints the evt tree of one function as Lua. A node is written the one way that its kind has.
 */
class FunctionPrinter {
 public:
    FunctionPrinter(std::span<const EvtInstruction> instructions, EvtRunMode mode, std::string *dst) : _instructions(instructions), _mode(mode), _dst(dst) {}

    /**
     * @param opening                   Line that opens the function.
     * @param closing                   Line that closes it.
     * @param body                      Block that is the whole function.
     */
    void print(std::string_view opening, std::string_view closing, const EvtIrNode &body) {
        printLine(0, "{}", opening);
        if (_mode == EVT_RUN_TOPIC_CHECK) // The variables go first, because Lua has no goto into the scope of a variable.
            printLine(1, "local visible = true");
        if (hasRandom(body))
            printLine(1, "local i");
        printBlock(body, 1);
        printLine(0, "{}", closing);
    }

 private:
    template<class... Args>
    void printLine(int depth, fmt::format_string<Args...> format, Args &&... args) {
        for (int i = 0; i < depth; i++)
            *_dst += INDENT;
        fmt::format_to(std::back_inserter(*_dst), format, std::forward<Args>(args)...);
        *_dst += '\n';
    }

    void printBlock(const EvtIrNode &block, int depth) {
        for (const EvtIrNode &statement : block.children) {
            switch (statement.kind) {
            case EVT_IR_ACTION:
                printLine(depth, "{}", instructionText(_instructions[statement.instruction]));
                break;
            case EVT_IR_IF:
                printLine(depth, "if {} then", conditionText(statement.children[0]));
                printBlock(statement.children[1], depth + 1);
                if (statement.children.size() > 2) {
                    printLine(depth, "else");
                    printBlock(statement.children[2], depth + 1);
                }
                printLine(depth, "end");
                break;
            case EVT_IR_RANDOM:
                printLine(depth, "i = Game.Rand() % {}", statement.armIndices.size());
                for (size_t arm = 0; arm < statement.children.size(); arm++) {
                    if (statement.isLastArmElse && arm + 1 == statement.children.size()) {
                        printLine(depth, "else");
                    } else {
                        printLine(depth, "{} {} then", arm == 0 ? "if" : "elseif", rollText(statement, arm));
                    }
                    printBlock(statement.children[arm], depth + 1);
                }
                if (!statement.children.empty())
                    printLine(depth, "end");
                break;
            case EVT_IR_LABEL:
                printLine(depth - 1, "::{}::", labelName(statement.instruction)); // One step out, to stand out from the code that it marks.
                break;
            case EVT_IR_GOTO:
                printLine(depth, "goto {}", labelName(statement.instruction));
                break;
            case EVT_IR_RETURN: {
                std::string_view text = _mode == EVT_RUN_TOPIC_CHECK ? "return visible" : "return";
                if (&statement == &block.children.back()) {
                    printLine(depth, "{}", text);
                } else {
                    printLine(depth, "do {} end", text); // Lua takes a return only as the last statement of a block.
                }
                break;
            }
            case EVT_IR_BLOCK:
            case EVT_IR_CHECK:
            case EVT_IR_NOT:
                assert(false);
                break;
            }
        }
    }

    std::string conditionText(const EvtIrNode &condition) const {
        if (condition.kind == EVT_IR_NOT)
            return "not " + conditionText(condition.children[0]);

        assert(condition.kind == EVT_IR_CHECK);
        return instructionText(_instructions[condition.instruction]);
    }

    /**
     * @param ir                        Instruction that a statement or a condition is made of.
     * @return                          The statement, or the condition.
     */
    static std::string instructionText(const EvtInstruction &ir) {
        switch (ir.opcode) {
        case EVENT_SetCanShowDialogItem:
            return ir.data.can_show_npc_dialogue ? "visible = true" : "visible = false";
        case EVENT_OnCanShowDialogItemCmp: // A topic check tries the variable on every character, and so does a `Cmp` for the whole party.
            return "evt.All.Cmp" + ir.scriptArguments();
        case EVENT_CanShowTopic_IsActorKilled: // MMExtension has no function for the kill check of a topic, its decompiler prints the plain one.
            return "evt.CheckMonstersKilled" + ir.scriptArguments();
        default:
            return ir.scriptCall();
        }
    }

    /**
     * @param random                    A random jump.
     * @param arm                       One of its children.
     * @return                          The condition that holds for the numbers that pick the arm, `i == 0 or i == 2`.
     */
    static std::string rollText(const EvtIrNode &random, int arm) {
        std::string result;
        for (size_t number = 0; number < random.armIndices.size(); number++)
            if (random.armIndices[number] == arm)
                result += fmt::format("{}i == {}", result.empty() ? "" : " or ", number);
        return result;
    }

    std::string labelName(int instruction) const {
        return fmt::format("_{}", _instructions[instruction].step);
    }

 private:
    std::span<const EvtInstruction> _instructions;
    EvtRunMode _mode;
    std::string *_dst;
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
    std::pair<int, std::string_view> parts[] = {{timer.daily_start_hour, "Hour"}, {timer.daily_start_minute, "Minute"}, {timer.daily_start_second, "Second"}};
    for (auto [count, unit] : parts)
        if (count != 0)
            start += fmt::format("{}{}*const.{}", start.empty() ? "" : " + ", count, unit);
    if (start.empty())
        start = "0";

    return fmt::format("const.Day, {}{}", start, ir.opcode == EVENT_OnTimer ? ", false" : "");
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
        EvtIrNode body = structureFunction(instructions, start, EVT_RUN_TOPIC_CHECK);
        if (!body.children.empty()) {
            body.children.push_back({EVT_IR_RETURN}); // A check that runs to its end returns what it has decided too.
            FunctionPrinter(instructions, EVT_RUN_TOPIC_CHECK, &result).print(fmt::format("evt.CanShowTopic[{}] = function()", eventId), "end", body);
        }
    }

    if (!program.isHintOnly(eventId)) {
        EvtIrNode body = structureFunction(instructions, start, EVT_RUN_EVENT);
        std::string opening = fmt::format("evt.{}[{}] = function()", source == EVT_SOURCE_GLOBAL ? "global" : "map", eventId);
        FunctionPrinter(instructions, EVT_RUN_EVENT, &result).print(opening, "end", body); // Even when it's empty. Only an event that doesn't exist shows "Nothing here".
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

        EvtIrNode body = structureFunction(instructions, evtInstructionAt(instructions, ir.step + 1), EVT_RUN_EVENT);
        if (!body.children.empty())
            FunctionPrinter(instructions, EVT_RUN_EVENT, &result).print(opening, closing, body);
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
        if (eventId == 0)
            continue; // The engine takes 0 for no event, and never runs what a file holds under it.

        std::string code = decompileEvent(program, eventId, source);
        if (!code.empty())
            result += code + "\n";
    }
    return result;
}
