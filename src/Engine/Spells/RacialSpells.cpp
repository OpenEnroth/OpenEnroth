#include "RacialSpells.h"

#include <vector>

#include "Engine/Engine.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/CharacterMM8Abilities.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"

SpriteId racialSpellSprite(SpellId spell) {
    switch (spell) {
    case SPELL_DARK_ELF_BLIND:          return SPRITE_SPELL_DARK_ELF_BLIND;
    case SPELL_DARK_ELF_DARKFIRE_BOLT:  return SPRITE_SPELL_DARK_ELF_DARKFIRE_BOLT;
    case SPELL_VAMPIRE_LIFEDRAIN:       return SPRITE_SPELL_VAMPIRE_LIFEDRAIN;
    case SPELL_VAMPIRE_CHARM:           return SPRITE_SPELL_VAMPIRE_CHARM;
    case SPELL_DRAGON_FEAR:             return SPRITE_SPELL_DRAGON_FEAR;
    case SPELL_DRAGON_FLAME_BLAST:      return SPRITE_SPELL_DRAGON_FLAME_BLAST;
    default:                            return SPRITE_NULL;
    }
}

static void frighten(Actor &actor, Mastery mastery, int skillLevel) {
    if (supertypeForMonsterId(actor.monsterInfo.id) == MONSTER_SUPERTYPE_UNDEAD)
        return;
    if (actor.DoesDmgTypeDoDamage(DAMAGE_MIND))
        actor.buffs[ACTOR_BUFF_AFRAID].Apply(pParty->GetPlayingTime() + racialSpellDuration(SPELL_DRAGON_FEAR, mastery, skillLevel), mastery, 0, 0, -1);
}

void castDragonFearAround(Mastery mastery, int skillLevel) {
    if (mastery == MASTERY_GRANDMASTER) {
        for (Actor *actor : engine->vis->getActorsInViewport(4096))
            frighten(*actor, mastery, skillLevel);
        return;
    }

    for (Actor &actor : pActors)
        if (actor.CanBeDamaged() && (actor.pos - pParty->pos).length() <= 512)
            frighten(actor, mastery, skillLevel);
}

void castDragonWingBuffet() {
    for (Actor *actor : engine->vis->getActorsInViewport(2048)) {
        int monsterId = std::to_underlying(actor->monsterInfo.id);
        if (monsterId >= 142 && monsterId <= 144)
            continue; // The three Boulders, the one kind mm8.exe leaves out.

        switch (actor->aiState) {
        case AttackingMelee:
        case AttackingRanged1:
        case AttackingRanged2:
        case AttackingRanged3:
        case AttackingRanged4:
        case Removed:
        case Materializing:
        case Disabled:
            continue;
        default:
            break;
        }

        if (actor->aiState != Dying && actor->aiState != Dead)
            Actor::AI_Pain(actor->id, Pid(), 1);

        Vec3f away = actor->pos - pParty->pos;
        if (!Check_LineOfSight(actor->pos + Vec3f(0, 0, 50), pParty->pos + Vec3f(0, 0, pParty->eyeLevel)))
            continue;
        if (away.length() < 1)
            continue;
        actor->velocity = away / away.length() * 5000;
    }

    // Every loose object in view gets the same push, with no kind left out.
    for (SpriteObject *object : engine->vis->spriteObjectsInViewport(2048)) {
        Vec3f away = object->vPosition - pParty->pos;
        if (!Check_LineOfSight(object->vPosition + Vec3f(0, 0, 50), pParty->pos + Vec3f(0, 0, pParty->eyeLevel)))
            continue;
        if (away.length() < 1)
            continue;
        object->vVelocity = away / away.length() * 5000;
    }
}

bool applyRacialSpellImpact(const SpriteObject &object, Pid target) {
    if (target.type() != OBJECT_Actor)
        return false;

    Actor &hit = pActors[target.id()];
    Time expireTime = pParty->GetPlayingTime() + racialSpellDuration(object.uSpellID, object.spell_skill, object.spell_level);

    switch (object.uSpellID) {
    case SPELL_DARK_ELF_BLIND:
        if (!hit.DoesDmgTypeDoDamage(DAMAGE_MIND))
            return false;
        hit.buffs[ACTOR_BUFF_MELEE_ONLY].Apply(expireTime, object.spell_skill, 0, 0, -1);
        hit.buffs[ACTOR_BUFF_BLIND].Apply(expireTime, object.spell_skill, 0, 0, -1);
        return true;

    case SPELL_DRAGON_FEAR:
        if (!hit.DoesDmgTypeDoDamage(DAMAGE_MIND))
            return false;
        hit.buffs[ACTOR_BUFF_AFRAID].Apply(expireTime, object.spell_skill, 0, 0, -1);
        return true;

    case SPELL_VAMPIRE_CHARM: {
        bool charmed = false;
        for (Actor &actor : pActors) {
            if (!actor.CanBeDamaged() || (actor.pos - hit.pos).length() > 256)
                continue;
            if (!actor.DoesDmgTypeDoDamage(DAMAGE_MIND))
                continue;
            actor.buffs[ACTOR_BUFF_BERSERK].Reset();
            actor.buffs[ACTOR_BUFF_ENSLAVED].Reset();
            actor.buffs[ACTOR_BUFF_CHARM].Apply(expireTime, object.spell_skill, 0, 0, -1);
            charmed = true;
        }
        return charmed;
    }

    default:
        return false;
    }
}
