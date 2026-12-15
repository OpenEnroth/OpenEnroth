#pragma once

#include <array>
#include <string>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/ChestEnums.h"
#include "Engine/Objects/SpriteEnums.h"
#include "Engine/Objects/ActorEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Graphics/FaceEnums.h"
#include "Engine/Spells/SpellEnums.h"
#include "Engine/Data/SoundEnums.h"

#include "Core/Time/Duration.h"

class InputStream;

/**
 * When a timer fires. `EvtTimerType` says what `duration` is for each type.
 */
struct EvtTimerSchedule {
    EvtTimerType type = EVT_TIMER_INTERVAL;
    Duration duration;
};

class EvtInstruction {
 public:
    EvtInstruction() = default;
    explicit EvtInstruction(EvtOpcode opcode) : opcode(opcode), data() {}

    /**
     * @return                          The instruction's step, its command and all of its fields by name, the steps
     *                                  that it can jump to included, e.g.
     *                                  `0: evt.Cmp{VarNum = "QBits", Value = 240, jump = 7}`. For an instruction
     *                                  that `scriptCall()` takes, that's the call with the step in front and the jump
     *                                  among its fields. It's for logging.
     */
    std::string toString() const;

    /**
     * @return                          The instruction as a call of its command in a script, with MMExtension's
     *                                  names and every argument by name, e.g. `evt.Cmp{VarNum = "QBits", Value = 240}`.
     *                                  An argument has the value that a script passes for it, which for a monster id
     *                                  is one less than the engine's. The step that the instruction can jump to isn't
     *                                  an argument. The instruction must not be a random jump, which is only steps to
     *                                  jump to.
     */
    std::string scriptCall() const;

    /**
     * @return                          When the timer fires. The instruction must be an `OnTimer` or an `OnLongTimer`.
     */
    EvtTimerSchedule timerSchedule() const;

    /**
     * @param stream                    An evt record, from its step byte to its end.
     * @return                          The instruction of the record.
     * @throws Exception                If the record is malformed.
     */
    static EvtInstruction parse(InputStream &stream);

    EvtOpcode opcode = EVENT_Invalid;
    int step = 0;
    int target_step = 0;
    EvtTargetCharacter who = CHOOSE_PLAYER1;
    std::string str;
    union {
        HouseId house_id;
        int chest_id;
        PortraitId portrait_id;
        SpeechId speech_id;
        int text_id;
        Season season;
        int event_id;
        bool movie_unknown_field;
        bool can_show_npc_dialogue;
        struct {
            std::array<int, 6> random_goto;  // TODO(yoctozepto): only a byte is read in
            int random_goto_len;
        } random_goto_descr;
        struct {
            int npc_id;
            int greeting;
        } npc_descr;
        struct {
            int id;
            ItemId item;
            bool is_give;
        } npc_item_descr;
        struct {
            EvtVariable type;
            int value;
        } variable_descr;
        struct {
            SoundId sound_id;
            int x;
            int y;
        } sound_descr;
        struct {
            DamageType damage_type;
            int damage;
        } damage_descr;
        struct {
            ActorKillCheckPolicy policy;
            int param;
            int num;
        } actor_descr;
        struct {
            int id;
            ActorAttribute attr;
            bool is_set;
        } actor_flag_descr;
        struct {
            SpellId spell_id;
            Mastery spell_mastery;
            int spell_level;
            int fromx;
            int fromy;
            int fromz;
            int tox;
            int toy;
            int toz;
        } spell_descr;
        struct {
            int encounter; // 1-based index into the map's `MapData::encounters`, so 1 to 3.
            MonsterTier tier; // `MONSTER_TIER_INVALID` rolls a tier for each monster.
            int count; // 0 is the default. With a set tier, the default is one. With `MONSTER_TIER_INVALID`, it's a roll in the map encounter's count range.
            int x;
            int y;
            int z;
            int group;
            int uniqueNameIndex; // Index into `MonsterStats::uniqueNames`, 0 for the monsters' own name.
        } monster_descr;
        struct {
            bool is_yearly;
            bool is_monthly;
            bool is_weekly;
            int daily_start_hour;
            int daily_start_minute;
            int daily_start_second;
            int alt_halfmin_interval;
        } timer_descr;
        struct {
            bool is_nop;
            bool is_enable;
        } snow_descr;
        struct {
            int cog;
            bool is_visible;
        } sprite_texture_descr;
        struct {
            int door_id;
            DoorAction door_action;
        } door_descr;
        struct {
            int light_id;
            bool is_enable;
        } light_descr;
        struct {
            int npc_id;
            int index;
            int event_id;
        } npc_topic_descr;
        struct {
            int x;
            int y;
            int z;
            int yaw;
            int pitch;
            int zspeed;
            HouseId house_id;
            int exit_pic_id;
        } move_map_descr;
        struct {
            int cog;
            FaceAttribute face_bit;
            bool is_on;
        } faces_bit_descr;
        struct {
            SpriteId sprite;
            int x;
            int y;
            int z;
            int speed;
            int count;
            bool random_rotate;
        } summon_item_descr;
        struct {
            int npc_id;
            HouseId location_id;
        } npc_move_descr;
        struct {
            int groups_id;
            int group;
        } npc_groups_descr;
        struct {
            ItemTreasureLevel treasure_level;
            RandomItemType treasure_type;
            ItemId item_id;
        } give_item_descr;
        struct {
            int chest_id;
            ChestFlag flag;
            bool is_set;
        } chest_flag_descr;
        struct {
            Skill skill_type;
            Mastery skill_mastery; // MASTERY_NONE matches any mastery.
            int skill_level;
        } check_skill_descr;
    } data;
};
