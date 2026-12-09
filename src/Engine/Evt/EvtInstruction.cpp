#include "EvtInstruction.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <functional>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "Engine/Evt/EvtEnumFunctions.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstructionFields.h"
#include "Engine/Evt/LuaIr.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/Engine.h"

#include "Library/Binary/BinaryExceptions.h"
#include "Library/Binary/BinarySerialization.h"
#include "Library/Serialization/EnumSerialization.h"
#include "Library/Serialization/Serialization.h"

#include "Utility/Streams/InputStream.h"
#include "Utility/Exception.h"
#include "Utility/Lambda.h"

namespace {

// TODO(captainurist): tag this as MMExtension's names once serialization functions are told apart by tags.
MM_DEFINE_ENUM_SERIALIZATION_FUNCTIONS(FaceAttribute, CASE_SENSITIVE, {
    {FACE_IsPortal,         "IsPortal"},
    {FACE_IsSecret,         "IsSecret"},
    {FACE_FlowDown,         "ScrollDown"},
    {FACE_TexAlignDown,     "AlignTop"}, // TODO(captainurist): the two names disagree, find out which one is right.
    {FACE_IsFluid,          "IsWater"},
    {FACE_FlowUp,           "ScrollUp"},
    {FACE_FlowLeft,         "ScrollLeft"},
    {FACE_XY_PLANE,         "ProjectToXY"},
    {FACE_XZ_PLANE,         "ProjectToXZ"},
    {FACE_YZ_PLANE,         "ProjectToYZ"},
    {FACE_FlowRight,        "ScrollRight"},
    {FACE_TexAlignLeft,     "AlignLeft"},
    {FACE_IsInvisible,      "Invisible"},
    {FACE_ANIMATED,         "AnimatedTFT"},
    {FACE_TexAlignRight,    "AlignRight"},
    {FACE_TexAlignBottom,   "AlignBottom"},
    {FACE_TexMoveByDoor,    "MoveByDoor"},
    {FACE_EVENT_IS_HINT,    "IsEventJustHint"},
    {FACE_INDOOR_CARPET,    "AlternativeSound"},
    {FACE_INDOOR_SKY,       "IsSky"},
    {FACE_FlipNormalU,      "FlipU"},
    {FACE_FlipNormalV,      "FlipV"},
    {FACE_CLICKABLE,        "TriggerByClick"},
    {FACE_PRESSURE_PLATE,   "TriggerByStep"},
    {FACE_TriggerByMonster, "TriggerByMonster"},
    {FACE_TriggerByObject,  "TriggerByObject"},
    {FACE_ETHEREAL,         "Untouchable"},
    {FACE_IsLava,           "IsLava"},
    {FACE_IsPicked,         "HasData"} // TODO(captainurist): the two names disagree, find out which one is right.
})

// TODO(captainurist): tag this as MMExtension's names once serialization functions are told apart by tags.
MM_DEFINE_ENUM_SERIALIZATION_FUNCTIONS(ActorAttribute, CASE_SENSITIVE, {
    {ACTOR_FULL_AI_STATE, "Active"},
    {ACTOR_NEARBY,        "ShowOnMap"},
    {ACTOR_UNKNOW11,      "Invisible"}, // TODO(captainurist): rename to ACTOR_INVISIBLE.
    {ACTOR_FLEEING,       "NoFlee"}, // TODO(captainurist): the two names disagree, find out which one is right.
    {ACTOR_AGGRESSOR,     "Hostile"},
    {ACTOR_UNKNOW7,       "OnAlertMap"}, // TODO(captainurist): rename to ACTOR_ON_ALERT_MAP.
    {ACTOR_HAS_ITEM,      "TreasureGenerated"},
    {ACTOR_HOSTILE,       "ShowAsHostile"}
})

// TODO(captainurist): tag this as MMExtension's names once serialization functions are told apart by tags.
MM_DEFINE_ENUM_SERIALIZATION_FUNCTIONS(ChestFlag, CASE_SENSITIVE, {
    {CHEST_TRAPPED,      "Trapped"},
    {CHEST_ITEMS_PLACED, "ItemsPlaced"},
    {CHEST_OPENED,       "Identified"} // TODO(captainurist): the two names disagree, find out which one is right.
})

// TODO(captainurist): tag this as MMExtension's names once serialization functions are told apart by tags.
MM_DEFINE_ENUM_SERIALIZATION_FUNCTIONS(Mastery, CASE_SENSITIVE, {
    {MASTERY_NOVICE,      "Novice"},
    {MASTERY_EXPERT,      "Expert"},
    {MASTERY_MASTER,      "Master"},
    {MASTERY_GRANDMASTER, "GM"}
})

} // namespace

/**
 * @tparam T                            Type of a member of an instruction.
 * @return                              Name of the table of constants that MMExtension keeps the flags of type `T`
 *                                      in, as in `const.FacetBits.Untouchable`. Null if scripts have no names for `T`.
 */
template<class T>
static constexpr const char *luaConstTable() {
    if constexpr (std::is_same_v<T, FaceAttribute>) {
        return "FacetBits";
    } else if constexpr (std::is_same_v<T, ActorAttribute>) {
        return "MonsterBits";
    } else if constexpr (std::is_same_v<T, ChestFlag>) {
        return "ChestBits";
    } else {
        return nullptr;
    }
}

/**
 * @param[in,out] lua                   Tree to add to.
 * @param value                         Flags that scripts have names for.
 * @return                              The flags as a script writes them, e.g. `const.FacetBits.Untouchable`. Several
 *                                      flags are a sum, and the flags without a name are one hex number at its end.
 */
template<class T>
static int luaFlags(LuaIr &lua, T value) {
    int result = LuaIr::NONE;
    auto add = [&](int flags) {
        result = result == LuaIr::NONE ? flags : lua.binary(LUA_IR_ADD, result, flags);
    };

    auto bits = std::to_underlying(value);
    std::string name;
    for (auto bit = std::bit_floor(bits); bit != 0; bit >>= 1) { // From the highest flag down, like MMExtension's decompiler.
        if ((bits & bit) && trySerialize(static_cast<T>(bit), &name)) {
            add(lua.path({"const", luaConstTable<T>(), name}));
            bits &= ~bit;
        }
    }
    if (bits != 0)
        add(lua.hexNumber(bits));
    return result == LuaIr::NONE ? lua.number(0) : result;
}

/**
 * @param[in,out] lua                   Tree to add to.
 * @param value                         What a script passes for a field of an instruction.
 * @return                              The value as a script writes it.
 */
template<class T>
static int luaValue(LuaIr &lua, const T &value) {
    if constexpr (std::is_same_v<T, std::string>) {
        return lua.string(value);
    } else if constexpr (std::is_same_v<T, bool>) {
        return lua.boolean(value);
    } else if constexpr (std::is_same_v<T, EvtVariable>) {
        // A script passes a variable by name, as a string: `evt.Cmp("QBits", 240)`.
        std::string name;
        return trySerialize(value, &name) ? lua.string(name) : lua.number(std::to_underlying(value));
    } else if constexpr (std::is_same_v<T, EvtTargetCharacter>) {
        // A script passes a single player as a number, counted from 0, and the others by name, as a string:
        // `evt.ForPlayer(0)`, `evt.ForPlayer("All")`.
        std::string name;
        if (isSingleCharacter(value) || !trySerialize(value, &name))
            return lua.number(std::to_underlying(value));
        return lua.string(name);
    } else if constexpr (std::is_same_v<T, Mastery>) {
        // A script takes a mastery and a flag from MMExtension's constants: `const.Master`,
        // `const.FacetBits.Untouchable`.
        std::string name;
        return trySerialize(value, &name) ? lua.path({"const", name}) : lua.number(std::to_underlying(value));
    } else if constexpr (luaConstTable<T>() != nullptr) {
        return luaFlags(lua, value);
    } else if constexpr (std::is_enum_v<T>) {
        return lua.number(std::to_underlying(value));
    } else {
        static_assert(std::is_arithmetic_v<T>);
        return lua.number(value);
    }
}

/**
 * @param ir                            Instruction to look at.
 * @param source                        Evt file the instruction comes from, which picks the table its texts come from.
 * @return                              The text or the house that the instruction refers to by number, if it does and
 *                                      there is one.
 */
static std::string referencedText(const EvtInstruction &ir, EvtSource source) {
    switch (ir.opcode) {
    case EVENT_SpeakInHouse:
        return houseTable.indices().contains(ir.data.house_id) ? houseTable[ir.data.house_id].name : std::string();
    case EVENT_StatusText:
    case EVENT_ShowMessage:
        if (source == EVT_SOURCE_GLOBAL) // Then it's a topic text, from 1.
            return ir.data.text_id >= 1 && ir.data.text_id <= pNPCTopics.size() ? pNPCTopics[ir.data.text_id - 1].pText : std::string();
        [[fallthrough]];
    case EVENT_MouseOver:
    case EVENT_LocationName:
    case EVENT_InputString:
        return levelString(ir.data.text_id);
    default:
        return {};
    }
}

/**
 * @param opcode                        Opcode of an instruction.
 * @return                              MMExtension's name of the command.
 */
static std::string commandName(EvtOpcode opcode) {
    std::string result;
    if (!trySerialize(opcode, &result))
        result = fmt::format("Cmd{:02X}", std::to_underlying(opcode)); // What MMExtension calls a command that it has no name for.
    return result;
}

/**
 * @param[in,out] lua                   Tree to add to.
 * @param opcode                        Opcode of an instruction.
 * @return                              MMExtension's function for the command, e.g. `evt.Cmp`.
 */
static int luaCommand(LuaIr &lua, EvtOpcode opcode) {
    std::string name = commandName(opcode);
    int result = lua.name("evt");
    for (auto part : std::views::split(name, '.')) // The commands of a topic check have a dot in their names.
        result = lua.index(result, lua.string(std::string_view(part)));
    return result;
}

std::string EvtInstruction::toString(EvtSource source) const {
    LuaIr lua;
    int fields = lua.table();
    bool isKnown = visitEvtFields(*this, [&]<class Member>(auto, const char *fieldName, const Member *member, auto &&, auto &&toScript) {
        if constexpr (!std::is_void_v<Member>)
            lua.append(fields, lua.field(lua.name(fieldName), luaValue(lua, toScript(*member))));
    });
    if (!isKnown)
        return fmt::format("{}: UNPROCESSED/{}", step, commandName(opcode));

    std::string result = fmt::format("{}: ", step);
    lua.print(lua.call(luaCommand(lua, opcode), {fields}), result);
    if (std::string text = referencedText(*this, source); !text.empty())
        result += fmt::format("  -- {}", luaString(text));
    return result;
}

int EvtInstruction::scriptCall(LuaIr &lua) const {
    int result = lua.call(luaCommand(lua, opcode));
    addScriptArguments(lua, result);
    return result;
}

void EvtInstruction::addScriptArguments(LuaIr &lua, int call) const {
    int count = 0;
    bool takesVariable = false;
    bool isKnown = visitEvtFields(*this, [&]<class Member>(auto, const char *, const Member *member, auto &&, auto &&) {
        if constexpr (!std::is_void_v<Member>) {
            if (isJumpTarget(member))
                return;

            takesVariable = takesVariable || std::is_same_v<Member, EvtVariable>;
            count++;
        }
    });
    assert(isKnown);

    // MMExtension's decompiler passes a single argument and the arguments of a command on a variable by position, and
    // the rest by name, in a table.
    bool isPositional = count <= 1 || takesVariable;
    int arguments = isPositional ? call : lua.table();
    visitEvtFields(*this, [&]<class Member>(auto, const char *fieldName, const Member *member, auto &&, auto &&toScript) {
        if constexpr (!std::is_void_v<Member>) {
            if (isJumpTarget(member))
                return;

            int value = luaValue(lua, toScript(*member));
            lua.append(arguments, isPositional ? value : lua.field(lua.name(fieldName), value));
        }
    });
    if (!isPositional)
        lua.append(call, arguments);
}

EvtTimerType EvtInstruction::timerType() const {
    assert(opcode == EVENT_OnTimer || opcode == EVENT_OnLongTimer);

    if (data.timer_descr.alt_halfmin_interval != 0)
        return EVT_TIMER_INTERVAL;
    if (data.timer_descr.is_yearly)
        return EVT_TIMER_YEARLY;
    if (data.timer_descr.is_monthly)
        return EVT_TIMER_MONTHLY;
    if (data.timer_descr.is_weekly)
        return EVT_TIMER_WEEKLY;
    return EVT_TIMER_DAILY;
}

bool EvtInstruction::isJumpTarget(const void *member) const {
    if (opcode == EVENT_RandomGoTo) // Its targets share their place in the union with the fields of other commands.
        return std::ranges::contains(data.random_goto_descr.random_goto, member, [](const int &target) -> const void * { return &target; });
    return member == &target_step;
}

EvtInstruction EvtInstruction::parse(InputStream &stream) {
    EvtInstruction ir = {};  // A zeroed member may be unset or may be a real 0, the two are not distinguishable here.

    uint8_t step = 0;
    uint8_t opcode = 0;
    deserialize(stream, &step);
    deserialize(stream, &opcode);
    ir.step = step;
    ir.opcode = static_cast<EvtOpcode>(opcode);

    // TODO(captainurist): verify enum ranges here.
    bool isKnown = visitEvtFields(ir, [&]<class Wire, class Member>(std::type_identity<Wire>, const char *name, Member *member, auto &&toMember, auto &&) {
        if constexpr (std::is_same_v<Wire, std::string>) {
            deserialize(stream, member, tags::nullTerminated);
            return;
        }

        Wire stored = {};
        deserialize(stream, &stored);

        if constexpr (std::is_enum_v<Member>)
            if (!std::in_range<std::underlying_type_t<Member>>(stored)) // The cast below would cut the value down to the enum's size.
                throw Exception("Value '{}' is out of range for evt field '{}'", stored, name);

        if constexpr (!std::is_void_v<Member>)
            *member = static_cast<Member>(toMember(stored));
    });
    if (!isKnown)
        throw Exception("Unknown evt type: {}", std::to_underlying(ir.opcode));

    if (ir.opcode == EVENT_RandomGoTo) {
        auto &jumps = ir.data.random_goto_descr;
        jumps.random_goto_len = std::ranges::count_if(jumps.random_goto, _1 > 0);
        if (jumps.random_goto_len == 0)
            throw Exception("RandomGoTo event has 0 targets");
    }

    if (stream.position() != stream.size())
        throwBinarySerializationLeftoverDataError(stream.position(), stream.size() - stream.position(), typeid(EvtInstruction).name());

    return ir;
}
