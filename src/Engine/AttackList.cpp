#include "AttackList.h"

#include <vector>

#include "Engine/Engine.h"

std::vector<AttackDescription> attackList;

void pushMeleeAttack(Pid pid, Vec3f pos, ActorAbility ability) {
    // Registered melee attack use the same distance as ranged attacks
    float effectDistance = engine->config->gameplay.RangedAttackDepth.value();
    attackList.push_back({pid, pos, effectDistance, true, ability});
}

void pushAoeAttack(Pid pid, float aoeDistance, Vec3f pos, ActorAbility ability) {
    attackList.push_back({pid, pos, aoeDistance, false, ability});
}
