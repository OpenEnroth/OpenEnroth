#include <optional>
#include <string>
#include <string_view>

#include "Testing/Game/GameTest.h"

#include "Core/Time/Time.h"

#include "Engine/Engine.h"
#include "Engine/Evt/EvtScripts.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Party.h"

#include "Utility/ScopeGuard.h"

static const int TEST_TIMER = 1000000; // Past the handles that the scripts take, which count up from 1.

class TimerScripts : public EvtScripts {
    // Counts how many times the test timer fires, and reports a map transition from it if told to.
 public:
    TimerScripts() : _oldScripts(engine->_evtScripts) {
        engine->_evtScripts = this;
    }

    virtual ~TimerScripts() {
        engine->_evtScripts = _oldScripts;
    }

    virtual void loadGlobalScripts() override {}
    virtual void loadMapScripts(std::string_view) override {}
    virtual bool hasEvent(EvtSource, int) const override { return false; }
    virtual EvtTransition runEvent(const EvtContext &) override { return EVT_TRANSITION_NONE; }
    virtual EvtTransition resumeEvent(int) override { return EVT_TRANSITION_NONE; }
    virtual std::optional<std::string> eventHint(int) const override { return std::nullopt; }
    virtual std::optional<bool> canShowTopic(int) override { return std::nullopt; }
    virtual EvtTransition onMapLoad() override { return EVT_TRANSITION_NONE; }
    virtual void onMapLeave() override {}

    virtual EvtTransition fireTimer(int handle) override {
        if (handle != TEST_TIMER)
            return EVT_TRANSITION_NONE;
        fires++;
        return transition;
    }

    int fires = 0;
    EvtTransition transition = EVT_TRANSITION_NONE;

 private:
    EvtScripts *_oldScripts = nullptr;
};

static void tickFor(EngineController &game, Duration duration) {
    Time end = pParty->GetPlayingTime() + duration;
    while (pParty->GetPlayingTime() < end)
        game.tick();
}

GAME_TEST(Processor, GameTimerThatStartsATransition) {
    // A game timer whose callback starts a map transition should still wait a full period before it fires again.
    game.startNewGame();
    TimerScripts scripts;
    scripts.transition = EVT_TRANSITION_STARTED;
    addTimer(TEST_TIMER, {.type = EVT_TIMER_INTERVAL, .duration = Duration::fromMinutes(5)}, EVT_TIMER_START_NOW, EVT_TIMER_KIND_REGULAR,
             EVT_TIMER_LIFETIME_GAME);
    MM_AT_SCOPE_EXIT(removeTimer(TEST_TIMER));
    tickFor(game, Duration::fromMinutes(7));
    EXPECT_EQ(scripts.fires, 1);
    tickFor(game, Duration::fromMinutes(5));
    EXPECT_EQ(scripts.fires, 2);
}

GAME_TEST(Processor, TimerCountsFromNow) {
    // A daily timer that counts from now should fire at its time of day, not at once on a first visit.
    game.startNewGame();
    TimerScripts scripts;
    Time now = pParty->GetPlayingTime();
    Duration timeOfDay = now - Time::fromDays(now.toDays()) + Duration::fromMinutes(1);
    addTimer(TEST_TIMER, {.type = EVT_TIMER_DAILY, .duration = timeOfDay}, EVT_TIMER_START_NOW, EVT_TIMER_KIND_REGULAR, EVT_TIMER_LIFETIME_MAP);
    MM_AT_SCOPE_EXIT(removeTimer(TEST_TIMER));
    tickFor(game, Duration::fromSeconds(30));
    EXPECT_EQ(scripts.fires, 0);
    tickFor(game, Duration::fromMinutes(1));
    EXPECT_EQ(scripts.fires, 1);
}
