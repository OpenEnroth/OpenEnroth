#include "ActorTapeRecorder.h"

#include <algorithm>
#include <cassert>
#include <deque>
#include <functional>

#include "Utility/Lambda.h"

ActorTapeRecorder::ActorTapeRecorder(TestController *controller) : _controller(controller) {
    assert(controller);
}

std::deque<Actor> &ActorTapeRecorder::actors() {
    return pActors;
}

TestTape<int> ActorTapeRecorder::totalHp() {
    return _controller->recordTape([] {
        int result = 0;
        for (const Actor &actor : pActors)
            result += std::max(0, static_cast<int>(actor.hp));
        return result;
    });
}

TestTape<int> ActorTapeRecorder::totalCount() {
    return _controller->recordTape([] {
        return static_cast<int>(std::ranges::count_if(pActors, [] (AIState state) { return state != Removed; }, &Actor::aiState));
    });
}

TestMultiTape<MonsterId> ActorTapeRecorder::monsterIds() {
    return _controller->recordTape([] {
        AccessibleVector<MonsterId> result;
        for (const Actor &actor : actors())
            if (actor.aiState != Removed)
                result.push_back(actor.monsterInfo.id);
        return result;
    });
}

TestTape<int> ActorTapeRecorder::countByState(AIState state) {
    return _controller->recordTape([state] {
        return static_cast<int>(std::ranges::count(actors(), state, &Actor::aiState));
    });
}

TestTape<int> ActorTapeRecorder::countByBuff(ActorBuff buff) {
    return _controller->recordTape([buff] {
        return static_cast<int>(std::ranges::count_if(actors(), [buff] (const Actor &actor) {
            return actor.buffs[buff].Active();
        }));
    });
}

TestMultiTape<int> ActorTapeRecorder::idsByState(AIState state) {
    return _controller->recordTape([state] {
        AccessibleVector<int> result;
        for (const Actor &actor : actors())
            if (actor.aiState == state)
                result.push_back(actor.id);
        return result;
    });
}

TestMultiTape<int> ActorTapeRecorder::idsByBuff(ActorBuff buff) {
    return _controller->recordTape([buff] {
        AccessibleVector<int> result;
        for (const Actor &actor : actors())
            if (actor.buffs[buff].Active())
                result.push_back(actor.id);
        return result;
    });
}

TestTape<int> ActorTapeRecorder::hp(int actorIndex) {
    return custom(actorIndex, std::bind<int>(&Actor::hp, _1));
}

TestMultiTape<int> ActorTapeRecorder::hps(std::initializer_list<int> actorIndices) {
    return custom(actorIndices, std::bind<int>(&Actor::hp, _1));
}

TestTape<AIState> ActorTapeRecorder::aiState(int actorIndex) {
    return custom(actorIndex, std::bind(&Actor::aiState, _1));
}

TestMultiTape<AIState> ActorTapeRecorder::aiStates(std::initializer_list<int> actorIndices) {
    return custom(actorIndices, std::bind(&Actor::aiState, _1));
}

TestTape<bool> ActorTapeRecorder::hasBuff(int actorIndex, ActorBuff buff) {
    return custom(actorIndex, [buff] (const Actor &actor) {
        return actor.buffs[buff].Active();
    });
}

TestMultiTape<bool> ActorTapeRecorder::haveBuffs(std::initializer_list<int> actorIndices, ActorBuff buff) {
    return custom(actorIndices, [buff] (const Actor &actor) {
        return actor.buffs[buff].Active();
    });
}

