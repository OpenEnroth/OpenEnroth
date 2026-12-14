#include "EvtInstruction.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "Engine/Evt/EvtEnumFunctions.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstructionFields.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/Engine.h"

#include "Library/Binary/BinaryExceptions.h"
#include "Library/Binary/BinarySerialization.h"
#include "Library/Serialization/EnumSerialization.h"
#include "Library/Serialization/Serialization.h"

#include "Utility/Streams/InputStream.h"
#include "Utility/String/Format.h"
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
 * @param text                          Text to quote.
 * @param[out] dst                      Buffer to add the text to, as a Lua string.
 */
static void printLuaString(std::string_view text, fmt::memory_buffer *dst) {
    dst->push_back('"');
    for (char c : text) {
        if (c == '"' || c == '\\') {
            dst->push_back('\\');
            dst->push_back(c);
        } else if (c == '\n') {
            fmt::format_to(std::back_inserter(*dst), "\\n");
        } else if (c == '\r') {
            fmt::format_to(std::back_inserter(*dst), "\\r");
        } else if (static_cast<unsigned char>(c) < 0x20) {
            fmt::format_to(std::back_inserter(*dst), "\\{:03}", static_cast<int>(c));
        } else {
            dst->push_back(c);
        }
    }
    dst->push_back('"');
}

/**
 * @param value                         Flags that scripts have names for.
 * @param[out] dst                      Buffer to add the flags to, as a script writes them, e.g.
 *                                      `const.FacetBits.Untouchable`. Several flags are a sum, and the flags without
 *                                      a name are one hex number at its end.
 */
template<class T>
static void printLuaFlags(T value, fmt::memory_buffer *dst) {
    auto bits = std::to_underlying(value);
    std::string_view separator;
    std::string name;
    for (auto bit = std::bit_floor(bits); bit != 0; bit >>= 1) { // From the highest flag down, like MMExtension's decompiler.
        if ((bits & bit) && trySerialize(static_cast<T>(bit), &name)) {
            fmt::format_to(std::back_inserter(*dst), "{}const.{}.{}", separator, luaConstTable<T>(), name);
            separator = " + ";
            bits &= ~bit;
        }
    }

    if (bits != 0) {
        fmt::format_to(std::back_inserter(*dst), "{}0x{:X}", separator, bits);
    } else if (separator.empty()) {
        dst->push_back('0');
    }
}

/**
 * @param value                         What a script passes for a field of an instruction.
 * @param[out] dst                      Buffer to add the value to, as a script writes it.
 */
template<class T>
static void printLuaValue(const T &value, fmt::memory_buffer *dst) {
    if constexpr (std::is_same_v<T, std::string>) {
        printLuaString(value, dst);
    } else if constexpr (std::is_same_v<T, bool>) {
        fmt::format_to(std::back_inserter(*dst), "{}", value);
    } else if constexpr (std::is_same_v<T, EvtVariable>) {
        // A script passes a variable by name, as a string: `evt.Cmp("QBits", 240)`.
        if (std::string name; trySerialize(value, &name)) {
            printLuaString(name, dst);
        } else {
            fmt::format_to(std::back_inserter(*dst), "{}", std::to_underlying(value));
        }
    } else if constexpr (std::is_same_v<T, EvtTargetCharacter>) {
        // A script passes a single player as a number, counted from 0, and the others by name, as a string:
        // `evt.ForPlayer(0)`, `evt.ForPlayer("All")`.
        if (std::string name; !isSingleCharacter(value) && trySerialize(value, &name)) {
            printLuaString(name, dst);
        } else {
            fmt::format_to(std::back_inserter(*dst), "{}", std::to_underlying(value));
        }
    } else if constexpr (std::is_same_v<T, Mastery>) {
        // A script takes a mastery and a flag from MMExtension's constants: `const.Master`,
        // `const.FacetBits.Untouchable`.
        if (std::string name; trySerialize(value, &name)) {
            fmt::format_to(std::back_inserter(*dst), "const.{}", name);
        } else {
            fmt::format_to(std::back_inserter(*dst), "{}", std::to_underlying(value));
        }
    } else if constexpr (luaConstTable<T>() != nullptr) {
        printLuaFlags(value, dst);
    } else if constexpr (std::is_enum_v<T>) {
        fmt::format_to(std::back_inserter(*dst), "{}", std::to_underlying(value));
    } else {
        static_assert(std::is_arithmetic_v<T>);
        fmt::format_to(std::back_inserter(*dst), "{}", value);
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

static std::string commandName(EvtOpcode opcode) {
    std::string result;
    if (!trySerialize(opcode, &result))
        result = fmt::format("Cmd{:02X}", std::to_underlying(opcode)); // What MMExtension calls a command that it has no name for.
    return result;
}

std::string EvtInstruction::toString(EvtSource source) const {
    fmt::memory_buffer result; // It keeps 500 bytes inline, and doesn't allocate for a line up to that long.
    fmt::format_to(std::back_inserter(result), "{}: evt.{}{{", step, commandName(opcode));

    std::string_view separator;
    bool isKnown = visitEvtFields(*this, [&]<class Member>(auto, const char *fieldName, const Member *member, auto &&, auto &&toScript) {
        if constexpr (!std::is_void_v<Member>) {
            fmt::format_to(std::back_inserter(result), "{}{} = ", separator, fieldName);
            printLuaValue(toScript(*member), &result);
            separator = ", ";
        }
    });
    if (!isKnown)
        return fmt::format("{}: UNPROCESSED/{}", step, commandName(opcode));

    result.push_back('}');
    if (std::string text = referencedText(*this, source); !text.empty()) {
        fmt::format_to(std::back_inserter(result), "  -- ");
        printLuaString(text, &result);
    }
    return fmt::to_string(result);
}

std::string EvtInstruction::scriptCall() const {
    return fmt::format("evt.{}{}", commandName(opcode), scriptArguments());
}

std::string EvtInstruction::scriptArguments() const {
    assert(opcode != EVENT_RandomGoTo); // All that it holds is steps to jump to, and it keeps them in other members.

    int count = 0;
    bool takesVariable = false;
    bool isKnown = visitEvtFields(*this, [&]<class Member>(auto, const char *, const Member *member, auto &&, auto &&) {
        if constexpr (!std::is_void_v<Member>) {
            if (static_cast<const void *>(member) == &target_step)
                return;

            takesVariable = takesVariable || std::is_same_v<Member, EvtVariable>;
            count++;
        }
    });
    assert(isKnown);

    // A single argument and the arguments of a command on a variable go by position, as MMExtension's decompiler writes
    // them. The rest go by name, in a table.
    bool isPositional = count <= 1 || takesVariable;
    fmt::memory_buffer result;
    result.push_back(isPositional ? '(' : '{');
    std::string_view separator;
    visitEvtFields(*this, [&]<class Member>(auto, const char *fieldName, const Member *member, auto &&, auto &&toScript) {
        if constexpr (!std::is_void_v<Member>) {
            if (static_cast<const void *>(member) == &target_step)
                return;

            fmt::format_to(std::back_inserter(result), "{}", separator);
            if (!isPositional)
                fmt::format_to(std::back_inserter(result), "{} = ", fieldName);
            printLuaValue(toScript(*member), &result);
            separator = ", ";
        }
    });
    result.push_back(isPositional ? ')' : '}');
    return fmt::to_string(result);
}

EvtTimerSchedule EvtInstruction::timerSchedule() const {
    assert(opcode == EVENT_OnTimer || opcode == EVENT_OnLongTimer);

    const auto &timer = data.timer_descr;
    if (timer.alt_halfmin_interval != 0)
        return {EVT_TIMER_INTERVAL, Duration::fromSeconds(timer.alt_halfmin_interval * 30)};
    if (timer.is_yearly)
        return {EVT_TIMER_YEARLY};
    if (timer.is_monthly)
        return {EVT_TIMER_MONTHLY};
    if (timer.is_weekly)
        return {EVT_TIMER_WEEKLY};
    return {EVT_TIMER_DAILY, Duration::fromHours(timer.daily_start_hour) + Duration::fromMinutes(timer.daily_start_minute) +
                             Duration::fromSeconds(timer.daily_start_second)};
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
