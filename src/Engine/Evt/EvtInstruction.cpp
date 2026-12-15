#include "EvtInstruction.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "Engine/Evt/EvtEnumFunctions.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtInstructionFields.h"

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
 * @param text                          Text to quote.
 * @return                              The text as a Lua string.
 */
static std::string luaString(std::string_view text) {
    std::string result = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') {
            result += '\\';
            result += c;
        } else if (c == '\n') {
            result += "\\n";
        } else if (c == '\r') {
            result += "\\r";
        } else if (static_cast<unsigned char>(c) < 0x20) {
            result += fmt::format("\\{:03}", static_cast<int>(c));
        } else {
            result += c;
        }
    }
    result += '"';
    return result;
}

/**
 * @param value                         Flags that scripts have names for.
 * @return                              The flags as a script writes them, e.g. `const.FacetBits.Untouchable`. Several
 *                                      flags are a sum, and the flags without a name are one hex number at its end.
 */
template<class T>
static std::string luaFlags(T value) {
    auto bits = std::to_underlying(value);
    std::string result;
    for (auto bit = std::bit_floor(bits); bit != 0; bit >>= 1) { // From the highest flag down, like MMExtension's decompiler.
        std::string name;
        if ((bits & bit) && trySerialize(static_cast<T>(bit), &name)) {
            result += fmt::format("{}const.{}.{}", result.empty() ? "" : " + ", luaConstTable<T>(), name);
            bits &= ~bit;
        }
    }
    if (bits != 0)
        result += fmt::format("{}0x{:X}", result.empty() ? "" : " + ", bits);
    return result.empty() ? "0" : result;
}

/**
 * @param value                         Member of an instruction.
 * @return                              The member as a script writes it.
 */
template<class T>
static std::string toLua(const T &value) {
    if constexpr (std::is_same_v<T, std::string>) {
        return luaString(value);
    } else if constexpr (std::is_same_v<T, bool>) {
        return value ? "true" : "false";
    } else if constexpr (std::is_same_v<T, EvtVariable>) {
        // A script passes a variable by name, as a string: `VarNum = "QBits"`. So the name is in quotes.
        std::string name;
        return trySerialize(value, &name) ? luaString(name) : fmt::format("{}", std::to_underlying(value));
    } else if constexpr (std::is_same_v<T, EvtTargetCharacter>) {
        // A script passes a single player as a number and the others by name, as a string: `Player = 0`,
        // `Player = "All"`. So only a name is in quotes.
        std::string name;
        if (!trySerialize(value, &name))
            return fmt::format("{}", std::to_underlying(value));
        return isSingleCharacter(value) ? name : luaString(name);
    } else if constexpr (std::is_same_v<T, Mastery>) {
        // A script takes a mastery and a flag from MMExtension's constants: `const.Master`,
        // `const.FacetBits.Untouchable`. These name Lua values, so they have no quotes.
        Mastery mastery = value == MASTERY_NONE ? MASTERY_NOVICE : value; // A skill check takes novice for any mastery.
        std::string name;
        return trySerialize(mastery, &name) ? fmt::format("const.{}", name) : fmt::format("{}", std::to_underlying(value));
    } else if constexpr (luaConstTable<T>() != nullptr) {
        return luaFlags(value);
    } else if constexpr (std::is_enum_v<T>) {
        return fmt::format("{}", std::to_underlying(value));
    } else {
        static_assert(std::is_arithmetic_v<T>);
        return fmt::format("{}", value);
    }
}

/**
 * @param opcode                        Opcode of an instruction.
 * @return                              The function that a script calls for the instruction, after `evt.`.
 */
static std::string commandName(EvtOpcode opcode) {
    switch (opcode) {
    case EVENT_OnCanShowDialogItemCmp:
        return "All.Cmp"; // A topic check tries the variable on every character, and so does a `Cmp` for the whole party.
    case EVENT_CanShowTopic_IsActorKilled:
        return "CheckMonstersKilled"; // MMExtension has no function for the kill check of a topic, its decompiler prints the plain one.
    default:
        break;
    }

    std::string result;
    if (!trySerialize(opcode, &result))
        result = fmt::format("Cmd{:02X}", std::to_underlying(opcode)); // What MMExtension calls a command that it has no name for.
    return result;
}

namespace {

enum class JumpTargets {
    JUMP_TARGETS_SHOWN,
    JUMP_TARGETS_HIDDEN,
};
using enum JumpTargets;

} // namespace

/**
 * @param ir                            Instruction to print.
 * @param jumpTargets                   Whether `target_step` is printed among the fields.
 * @return                              The fields as a Lua table of the values that a script passes for them, by
 *                                      name, e.g. `{VarNum = "QBits", Value = 240}`. Nothing if the opcode is unknown.
 */
static std::optional<std::string> luaFields(const EvtInstruction &ir, JumpTargets jumpTargets) {
    std::string fields;
    bool isKnown = visitEvtFields(ir, [&]<class Member>(auto, const char *fieldName, const Member *member, auto &&, auto &&toScript) {
        if constexpr (!std::is_void_v<Member>) {
            if (jumpTargets == JUMP_TARGETS_HIDDEN && static_cast<const void *>(member) == &ir.target_step)
                return;

            fields += fmt::format("{}{} = {}", fields.empty() ? "" : ", ", fieldName, toLua(toScript(*member)));
        }
    });
    if (!isKnown)
        return std::nullopt;
    return fmt::format("{{{}}}", fields);
}

std::string EvtInstruction::toString() const {
    if (std::optional<std::string> fields = luaFields(*this, JUMP_TARGETS_SHOWN))
        return fmt::format("{}: evt.{}{}", step, commandName(opcode), *fields);
    return fmt::format("{}: UNPROCESSED/{}", step, commandName(opcode));
}

std::string EvtInstruction::scriptCall() const {
    assert(opcode != EVENT_RandomGoTo); // All that it holds is steps to jump to, and it keeps them in other members.

    std::optional<std::string> fields = luaFields(*this, JUMP_TARGETS_HIDDEN);
    assert(fields);
    return fmt::format("evt.{}{}", commandName(opcode), *fields);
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
