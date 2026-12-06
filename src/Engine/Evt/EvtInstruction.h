#pragma once

#include <array>
#include <string>
#include <string_view>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/ChestEnums.h"
#include "Engine/Objects/SpriteEnums.h"
#include "Engine/Objects/ActorEnums.h"
#include "Engine/Graphics/FaceEnums.h"
#include "Engine/Spells/SpellEnums.h"
#include "Engine/Data/SoundEnums.h"

class InputStream;

class EvtInstruction {
 public:
    EvtInstruction() = default;
    explicit EvtInstruction(EvtOpcode opcode) : opcode(opcode), data() {}

    // TODO(captainurist): drop the `source` parameter.
    /**
     * @param source                    Evt file the instruction comes from, which picks the table its texts come from.
     * @return                          The instruction's step, command and fields, all fields by name and the steps
     *                                  to jump to among them. It's for logging and looks like this:
     *                                  `0: evt.Cmp{VarNum = "QBits", Value = 240, jump = 7}`.
     */
    std::string toString(EvtSource source) const;

    /**
     * @return                          The instruction as a call of its command in a script, with MMExtension's
     *                                  names, e.g. `evt.Cmp("QBits", 240)`. The steps that the instruction can jump
     *                                  to aren't a part of it.
     */
    std::string scriptCall() const;

    /**
     * @return                          The arguments of `scriptCall()` with their brackets, e.g. `("QBits", 240)` or
     *                                  `{Id = 5, State = 2}`.
     */
    std::string scriptArguments() const;

    /**
     * @return                          When the timer fires. The instruction must be an `OnTimer` or an `OnLongTimer`.
     */
    EvtTimerType timerType() const;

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
        int movie_unknown_field; // TODO(captainurist): make this a bool.
        int can_show_npc_dialogue; // TODO(captainurist): make this a bool.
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
            int is_set; // TODO(captainurist): make this a bool.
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
            int type;
            int level;
            int count;
            int x;
            int y;
            int z;
            int group;
            int name_id;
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
            int hide; // TODO(captainurist): make this a bool.
        } sprite_texture_descr;
        struct {
            int door_id;
            DoorAction door_action;
        } door_descr;
        struct {
            int light_id;
            int is_enable; // TODO(captainurist): make this a bool.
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
            int is_on; // TODO(captainurist): make this a bool.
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
            int is_set; // TODO(captainurist): make this a bool.
        } chest_flag_descr;
        struct {
            Skill skill_type;
            Mastery skill_mastery; // MASTERY_NONE matches any mastery.
            int skill_level;
        } check_skill_descr;
    } data;
};

/**
 * @param text                          Text to quote.
 * @return                              The text as a Lua string.
 */
std::string luaString(std::string_view text);
