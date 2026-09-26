#include "EvtBindings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Evt/EvtEnumFunctions.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtInstructionFields.h"
#include "Engine/Evt/EvtInterpreter.h"
#include "Engine/Evt/EvtScripts.h"
#include "Engine/Evt/Processor.h"
#include "Engine/mm7_data.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/NPCTable.h"

#include "Library/Logger/Logger.h"
#include "Library/Serialization/Serialization.h"

#include "Utility/Exception.h"
#include "Utility/String/Ascii.h"

#include "ScriptingSystem.h"

/**
 * What one running handler executes its commands in.
 */
struct EvtScriptContext {
    EvtInterpreter interpreter;
};

static const int MAX_LEVEL_STRINGS = 1000; // Keeps a mistyped `evt.str` index from growing the string table without bound.

namespace {

/**
 * How a script calls an evt command.
 */
enum class EvtScriptCall {
    EVT_SCRIPT_CALL_NONE, // Not a function. Scripts do control flow, triggers, hints, topic checks and `evt.ForPlayer` in Lua.
    EVT_SCRIPT_CALL_ACTION,
    EVT_SCRIPT_CALL_CONDITION, // Returns whether the condition holds.
};
using enum EvtScriptCall;

} // namespace

static EvtScriptCall scriptCall(EvtOpcode opcode) {
    switch (opcode) {
    case EVENT_Exit:
    case EVENT_MouseOver:
    case EVENT_LocationName:
    case EVENT_RandomGoTo:
    case EVENT_InputString: // The interpreter asserts on it, there is no dialogue for the answer.
    case EVENT_OnTimer:
    case EVENT_ForPartyMember:
    case EVENT_Jmp:
    case EVENT_OnMapReload:
    case EVENT_OnLongTimer:
    case EVENT_OnCanShowDialogItemCmp:
    case EVENT_EndCanShowDialogItem:
    case EVENT_SetCanShowDialogItem:
    case EVENT_CanShowTopic_IsActorKilled:
    case EVENT_OnMapLeave:
        return EVT_SCRIPT_CALL_NONE;
    case EVENT_Compare:
    case EVENT_CheckSkill:
    case EVENT_IsActorKilled:
    case EVENT_CheckSeason:
        return EVT_SCRIPT_CALL_CONDITION;
    default:
        EvtInstruction ir(opcode);
        return visitEvtFields(ir, [](auto &&...) {}) ? EVT_SCRIPT_CALL_ACTION : EVT_SCRIPT_CALL_NONE;
    }
}

static bool isNil(const sol::object &value) {
    return !value.valid() || value.is<sol::lua_nil_t>();
}

static int64_t toInteger(double value, std::string_view what) {
    if (!std::isfinite(value) || std::abs(value) >= 0x1p53 || value != std::trunc(value)) // Past 2^53 a double doesn't hold every integer.
        throw Exception("{} takes a whole number smaller than 2^53 in magnitude, got {}", what, value);
    return static_cast<int64_t>(value);
}

static EvtTargetCharacter toPlayer(const sol::object &value, std::string_view what) {
    if (value.is<std::string>()) {
        EvtTargetCharacter result = CHOOSE_ACTIVE;
        if (tryDeserialize(value.as<std::string>(), &result))
            return result;
        throw Exception("{}: unknown player '{}'", what, value.as<std::string>());
    }

    if (!value.is<double>())
        throw Exception("{} takes a player number or name", what);
    int64_t result = toInteger(value.as<double>(), what);
    if (result < std::to_underlying(CHOOSE_PLAYER1) || result > std::to_underlying(CHOOSE_RANDOM))
        throw Exception("{}: player {} is out of range", what, result);
    return static_cast<EvtTargetCharacter>(result);
}

template<class Member>
static int64_t scriptNumber(const sol::object &value, std::string_view what) {
    if (isNil(value)) {
        if constexpr (std::is_same_v<Member, EvtVariable>)
            throw Exception("{} is required", what);
        return std::is_same_v<Member, Mastery> ? std::to_underlying(MASTERY_NOVICE) : 0;
    }

    if constexpr (std::is_same_v<Member, EvtVariable>) {
        if (value.is<std::string>()) {
            EvtVariable variable = VAR_Sex;
            if (!tryDeserialize(value.as<std::string>(), &variable))
                throw Exception("{}: unknown variable '{}'", what, value.as<std::string>());
            return std::to_underlying(variable);
        }
    }

    if (value.is<bool>())
        return value.as<bool>();
    if (!value.is<double>())
        throw Exception("{} takes a number", what);
    return toInteger(value.as<double>(), what);
}

/**
 * @param opcode                        Command that the script calls.
 * @param command                       Its name.
 * @param args                          Its arguments, by field name, by position, or a mix of the two.
 * @param player                        Current player of the script, for a player field that the call leaves out.
 * @return                              The instruction that runs the call.
 * @throws Exception                    If an argument isn't a field of the command, or doesn't fit it.
 */
static EvtInstruction scriptInstruction(EvtOpcode opcode, std::string_view command, const sol::table &args, EvtTargetCharacter player) {
    EvtInstruction result(opcode);

    std::vector<std::string_view> names; // In the order of positional arguments.
    visitEvtFields(result, [&](auto, const char *name, auto *member, auto &&, auto &&) {
        if (name && static_cast<const void *>(member) != &result.target_step)
            names.push_back(name);
    });
    for (const auto &[key, _] : args) {
        if (key.is<std::string>()) {
            if (!std::ranges::contains(names, key.as<std::string>()))
                throw Exception("evt.{} has no field '{}'", command, key.as<std::string>());
        } else if (!key.is<int>() || key.as<int>() < 1 || key.as<int>() > static_cast<int>(names.size())) {
            throw Exception("evt.{} takes {} arguments at most", command, names.size());
        }
    }

    int position = 0;
    visitEvtFields(result, [&]<class Wire, class Member>(std::type_identity<Wire>, const char *name, Member *member, auto &&, auto &&fromScript) {
        if (!name || static_cast<const void *>(member) == &result.target_step)
            return; // The flow that the instruction returns tells whether it jumped.

        position++;
        if constexpr (!std::is_void_v<Member>) {
            sol::object value = args[name];
            if (isNil(value))
                value = args[position];

            std::string what = fmt::format("evt.{}: field {}", command, name);
            if constexpr (std::is_same_v<Member, std::string>) {
                if (!isNil(value) && !value.is<std::string>())
                    throw Exception("{} takes a string", what);
                assignEvtField<Wire>(member, isNil(value) ? std::string() : value.as<std::string>(), name);
            } else if constexpr (std::is_same_v<Member, EvtTargetCharacter>) {
                assignEvtField<Wire>(member, isNil(value) ? player : toPlayer(value, what), name);
            } else if constexpr (std::is_same_v<Member, bool>) {
                assignEvtField<Wire>(member, fromScript(scriptNumber<Member>(value, what) != 0), name);
            } else {
                Member scriptValue = {}; // What the script passes, checked against the field before it's converted.
                assignEvtField<Wire>(&scriptValue, scriptNumber<Member>(value, what), name);
                assignEvtField<Wire>(member, fromScript(scriptValue), name);
            }
        }
    });
    return result;
}

/**
 * Rejects the values that the interpreter would use to index past a table, or that it asserts on. It takes evt files
 * as they ship and doesn't check these itself.
 *
 * @param command                       Name of the command.
 * @param ir                            The command as an instruction.
 * @param who                           Player that the command applies to.
 * @param context                       Event the command runs in.
 * @throws Exception                    If a value is out of range.
 */
static void checkIndices(std::string_view command, const EvtInstruction &ir, EvtTargetCharacter who, const EvtContext &context) {
    auto check = [&]<class T>(T value, T first, T last, std::string_view what) {
        auto number = [](T x) -> int64_t {
            if constexpr (std::is_enum_v<T>) {
                return std::to_underlying(x);
            } else {
                return x;
            }
        };
        if (value < first || value > last)
            throw Exception("evt.{}: {} {} is out of range [{}, {}]", command, what, number(value), number(first), number(last));
    };
    int lastNpc = pNPCStats->pNPCData.size() - 1;
    auto checkItem = [&](ItemId item) { check(item, ITEM_NULL, ITEM_LAST_VALID, "item"); };

    switch (ir.opcode) {
        case EVENT_SpeakInHouse:
            if (ir.data.house_id != HOUSE_THRONEROOM_WIN_GOOD && ir.data.house_id != HOUSE_THRONEROOM_WIN_EVIL)
                check(ir.data.house_id, HOUSE_FIRST, HOUSE_LAST, "house");
            break;
        case EVENT_MoveToMap:
            check(ir.data.move_map_descr.house_id, HOUSE_INVALID, HOUSE_LAST, "house");
            check(ir.data.move_map_descr.exit_pic_id, 0, static_cast<int>(pHouse_ExitPictures.size()) - 1, "icon");
            break;
        case EVENT_SpeakNPC:
            check(ir.data.npc_descr.npc_id, 0, lastNpc, "NPC");
            break;
        case EVENT_SetNPCGreeting:
            check(ir.data.npc_descr.npc_id, 0, lastNpc, "NPC");
            check(ir.data.npc_descr.greeting, 0, static_cast<int>(pNPCStats->pNPCGreetings.size()) - 1, "greeting");
            break;
        case EVENT_SetNPCTopic:
            check(ir.data.npc_topic_descr.npc_id, 0, lastNpc, "NPC");
            break;
        case EVENT_MoveNPC:
            check(ir.data.npc_move_descr.npc_id, 0, lastNpc, "NPC");
            break;
        case EVENT_SetNPCGroupNews:
            check(ir.data.npc_groups_descr.groups_id, 0, static_cast<int>(pNPCStats->pGroups.size()) - 1, "NPC group");
            break;
        case EVENT_GiveItem:
            check(ir.data.give_item_descr.treasure_level, ITEM_TREASURE_LEVEL_FIRST_RANDOM, ITEM_TREASURE_LEVEL_LAST_RANDOM, "treasure level");
            if (ir.data.give_item_descr.treasure_type != RANDOM_ITEM_ANY) // Types 1 to 19 don't exist.
                check(ir.data.give_item_descr.treasure_type, RANDOM_ITEM_WEAPON, RANDOM_ITEM_LAST_SPAWNABLE, "item type");
            checkItem(ir.data.give_item_descr.item_id);
            break;
        case EVENT_NPCSetItem:
        case EVENT_SetActorItem:
            checkItem(ir.data.npc_item_descr.item);
            break;
        case EVENT_CheckSeason:
            check(ir.data.season, SEASON_SPRING, SEASON_WINTER, "season");
            break;
        case EVENT_StatusText:
        case EVENT_ShowMessage:
            if (context.source == EVT_SOURCE_GLOBAL) // Then the text is an NPC topic, counted from 1.
                check(ir.data.text_id, 1, static_cast<int>(pNPCTopics.size()), "topic text");
            break;
        case EVENT_ChangeEvent:
            if (context.objectPid.type() != OBJECT_Decoration)
                throw Exception("evt.{} works only in the event of a decoration", command);
            break;
        case EVENT_CheckSkill:
            if (who == CHOOSE_PARTY)
                throw Exception("evt.{} can't check the whole party, it checks one player", command);
            break;
        default:
            break;
    }
}

/**
 * @param context                       Context of the running handler.
 * @param state                         Lua state that gets the result.
 * @param name                          Command to run, e.g. "SetSprite".
 * @param args                          Its arguments, by field name, by position, or a mix of the two.
 * @param player                        Current player of the script, a number or a name.
 * @return                              Whether the command's condition held, or nil if it's not a condition. Then
 *                                      "ok", "exit" if the handler has to stop, or "wait" if it has to stop until
 *                                      the engine resumes the event.
 */
static std::tuple<sol::object, std::string> execute(EvtScriptContext &context, sol::this_state state, std::string_view name,
                                                    const sol::table &args, const sol::object &player) {
    EvtOpcode opcode = EVENT_Invalid;
    if (!tryDeserialize(name, &opcode))
        throw Exception("evt.{} doesn't exist", name);
    EvtScriptCall call = scriptCall(opcode);
    if (call == EVT_SCRIPT_CALL_NONE)
        throw Exception("evt.{} can't be called from a script", name);

    EvtTargetCharacter who = toPlayer(player, "evt.Player");
    EvtInstruction ir = scriptInstruction(opcode, name, args, who);
    checkIndices(name, ir, who, context.interpreter.context());

    context.interpreter.setTargetCharacter(who);
    EvtFlow flow = context.interpreter.executeInstruction(ir);

    sol::object result = sol::make_object(state, sol::lua_nil);
    if (call == EVT_SCRIPT_CALL_CONDITION)
        result = sol::make_object(state, flow.type == EVT_FLOW_JUMP);

    switch (flow.type) {
        case EVT_FLOW_STOP:
            return {result, "exit"};
        case EVT_FLOW_YIELD:
            return {result, "wait"};
        default:
            return {result, "ok"};
    }
}

static EvtProgram &program(bool isGlobal) {
    return isGlobal ? engine->_globalEventMap : engine->_localEventMap;
}

/**
 * @param folder                        Folder to list.
 * @param filter                        Takes a file name in lower case and tells whether the file is wanted.
 * @return                              Paths of the wanted files, sorted.
 */
static std::vector<std::string> scriptsIn(std::string_view folder, std::function<bool(std::string_view)> filter) {
    std::vector<std::string> result;
    if (!dfs->exists(folder))
        return result;

    for (const DirectoryEntry &entry : dfs->ls(folder))
        if (entry.type == FILE_REGULAR && filter(ascii::toLower(entry.name)))
            result.push_back(fmt::format("{}/{}", folder, entry.name));
    std::ranges::sort(result);
    return result;
}

/**
 * @param lua                           Lua state to load into.
 * @param code                          Lua source.
 * @param chunkName                     Name that errors in the code are reported under.
 * @param environment                   Table that the code sees as its globals.
 * @return                              The loaded function and nil, or nil and the reason the code didn't load.
 */
static std::tuple<sol::object, sol::object> loadChunk(sol::state_view lua, std::string_view code, const std::string &chunkName,
                                                      const sol::table &environment) {
    sol::load_result chunk = lua.load(code, chunkName);
    if (!chunk.valid())
        return {sol::make_object(lua, sol::lua_nil), sol::make_object(lua, chunk.get<sol::error>().what())};
    sol::function result = chunk.get<sol::function>();
    lua["setfenv"](result, environment);
    return {result, sol::make_object(lua, sol::lua_nil)};
}

/**
 * @param period                        Timer period in ticks.
 * @param start                         Time of day in ticks that a daily timer fires at. A timer without it counts its
 *                                      period from the moment it's added, unless it's a refill timer with a calendar
 *                                      period. A daily one of those fires at midnight.
 * @param kind                          Which timers the timer is checked with.
 * @return                              When the timer fires.
 * @throws Exception                    If a timer can't fire like that.
 */
static EvtTimerSchedule timerSchedule(double period, std::optional<double> start, EvtTimerKind kind) {
    Duration duration = Duration::fromTicks(toInteger(period, "Timer: the period"));
    std::optional<EvtTimerType> calendarType;
    for (EvtTimerType type : {EVT_TIMER_DAILY, EVT_TIMER_WEEKLY, EVT_TIMER_MONTHLY, EVT_TIMER_YEARLY})
        if (periodForTimerType(type) == duration)
            calendarType = type;

    EvtTimerSchedule result;
    if (!start && !(kind == EVT_TIMER_KIND_REFILL && calendarType)) {
        if (duration <= 0_ticks)
            throw Exception("Timer: the period has to be positive, got {} ticks", duration.ticks());
        result.type = EVT_TIMER_INTERVAL;
        result.duration = duration;
    } else {
        if (!calendarType)
            throw Exception("Timer: a timer with a start time fires every const.Day, const.Week, const.Month or const.Year");
        if (start && *start != 0 && duration != Duration::fromDays(1))
            throw Exception("Timer: only a daily timer takes a start time");
        Duration timeOfDay = Duration::fromTicks(toInteger(std::floor(start.value_or(0)), "Timer: the start")); // Seconds are fractions of a tick.
        if (timeOfDay < 0_ticks || timeOfDay >= Duration::fromDays(1))
            throw Exception("Timer: the start has to be a time of day");
        result.type = *calendarType;
        if (result.type == EVT_TIMER_DAILY)
            result.duration = timeOfDay;
    }
    return result;
}

sol::table EvtBindings::createBindingTable(sol::state_view &solState) const {
    solState.new_usertype<EvtScriptContext>("EvtScriptContext", sol::no_constructor,
        "execute", &execute,
        "isMapExitTriggered", [](const EvtScriptContext &context) { return context.interpreter.isMapExitTriggered(); });

    return solState.create_table_with(
        "newContext", sol::as_function([](int eventId, bool isGlobal, int targetPid, bool canShowMessages) {
            auto result = std::make_unique<EvtScriptContext>();
            result->interpreter.prepareInstructions(EvtContext(isGlobal ? EVT_SOURCE_GLOBAL : EVT_SOURCE_MAP, eventId, Pid::fromPacked(targetPid), !canShowMessages));
            return result;
        }),
        "defaultPlayer", sol::as_function([] {
            return std::to_underlying(pParty->hasActiveCharacter() ? CHOOSE_ACTIVE : CHOOSE_RANDOM);
        }),
        "commands", sol::as_function([](sol::this_state state) {
            sol::state_view lua(state);
            sol::table result = lua.create_table();
            std::string name;
            for (int i = 0; i <= 0xFF; i++)
                if (scriptCall(static_cast<EvtOpcode>(i)) != EVT_SCRIPT_CALL_NONE && trySerialize(static_cast<EvtOpcode>(i), &name))
                    result.add(name);
            return result;
        }),
        "constants", sol::as_function([](sol::this_state state) {
            sol::state_view lua(state);
            sol::table result = lua.create_table();
            for (const EvtFlagConstant &constant : evtFlagConstants()) {
                std::string group(constant.group);
                if (!result[group].valid())
                    result[group] = lua.create_table();
                result[group][constant.name] = static_cast<double>(constant.value);
            }
            return result;
        }),
        "removeEvent", sol::as_function([](bool isGlobal, int eventId) {
            program(isGlobal).remove(eventId);
            if (!isGlobal)
                removeEventTriggers(eventId);
        }),
        "clearEvents", sol::as_function([](bool isGlobal) {
            program(isGlobal).clear();
            if (!isGlobal)
                removeEventTriggers(std::nullopt);
        }),
        "eventCount", sol::as_function([](bool isGlobal) { return program(isGlobal).eventCount(); }),
        "str", sol::as_function([](int index) -> std::optional<std::string> {
            if (index < 0 || index >= engine->_levelStrings.size())
                return std::nullopt;
            return engine->_levelStrings[index];
        }),
        "setStr", sol::as_function([](int index, std::string value) {
            if (index < 0 || index >= MAX_LEVEL_STRINGS)
                throw Exception("evt.str has room for strings 0 to {}, {} is outside", MAX_LEVEL_STRINGS - 1, index);
            if (index >= engine->_levelStrings.size())
                engine->_levelStrings.resize(index + 1);
            engine->_levelStrings[index] = std::move(value);
        }),
        "houseName", sol::as_function([](int houseId) -> std::optional<std::string> {
            if (!houseTable.indices().contains(static_cast<HouseId>(houseId)))
                return std::nullopt;
            return houseTable[static_cast<HouseId>(houseId)].name;
        }),
        "random", sol::as_function([](int hi) {
            if (hi < 1)
                throw Exception("Game.Rand() % {}: the modulus has to be positive", hi);
            return grng->random(hi);
        }),
        "time", sol::as_function([] { return static_cast<double>(pParty->GetPlayingTime().ticks()); }),
        "checkTimer", sol::as_function([](double period, std::optional<double> start, bool isRefill) {
            timerSchedule(period, start, isRefill ? EVT_TIMER_KIND_REFILL : EVT_TIMER_KIND_REGULAR);
        }),
        "addTimer", sol::as_function([](const sol::table &options, sol::main_protected_function callback) {
            EvtTimerKind kind = options.get_or("isRefill", false) ? EVT_TIMER_KIND_REFILL : EVT_TIMER_KIND_REGULAR;
            EvtTimerSchedule schedule = timerSchedule(options.get<double>("period"), options.get<std::optional<double>>("start"), kind);
            EvtTimerStart start = options.get_or("countsFromNow", false) ? EVT_TIMER_START_NOW : EVT_TIMER_START_LAST_VISIT;
            EvtTimerLifetime lifetime = options.get_or("isGlobal", false) ? EVT_TIMER_LIFETIME_GAME : EVT_TIMER_LIFETIME_MAP;
            return addTimer(schedule, start, kind, lifetime, [callback] {
                sol::protected_function_result result = callback();
                if (!result.valid()) {
                    MM_ERROR_IN(ScriptingSystem::ScriptingLogCategory, "Timer failed: {}", result.get<sol::error>().what());
                } else if (result.get<bool>()) {
                    onMapLeave(); // The handler sent the party to another map.
                }
            });
        }),
        "removeTimer", sol::as_function([](int handle) { removeTimer(handle); }),
        "mapScripts", sol::as_function([](std::string_view mapName) {
            std::string fileName = ascii::toLower(mapName) + ".lua";
            return sol::as_table(scriptsIn("scripts/maps", [&](std::string_view name) {
                return name == fileName || name.ends_with("." + fileName);
            }));
        }),
        "globalScripts", sol::as_function([] {
            return sol::as_table(scriptsIn("scripts/global", [](std::string_view name) { return name.ends_with(".lua"); }));
        }),
        "loadScript", sol::as_function([](sol::this_state state, std::string path, sol::table environment) {
            return loadChunk(state, dfs->read(path).str(), "@" + path, environment);
        }),
        "questBit", sol::as_function([](int bit) { return pParty->_questBits.test(static_cast<QuestBit>(bit)); }),
        "setQuestBit", sol::as_function([](int bit, bool value) { pParty->_questBits.set(static_cast<QuestBit>(bit), value); }),
        "mouseItem", sol::as_function([] { return std::to_underlying(pParty->pPickedItem.itemId); })
    );
}
