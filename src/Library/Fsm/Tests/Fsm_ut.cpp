#include <utility>
#include <memory>
#include <string>

#include "Testing/Unit/UnitTest.h"
#include "Library/Fsm/FsmBuilder.h"

class FsmTest : public testing::Test {
 protected:
    void _addState(std::string_view name, std::unique_ptr<FsmState> state, FsmTransitions transitions = {}) {
        auto entry = std::make_unique<FsmStateEntry>();
        entry->name = name;
        entry->state = std::move(state);
        entry->transitions = std::move(transitions);
        _states.insert({ name, std::move(entry) });
    }

    std::unique_ptr<Fsm> _createFsm(std::string_view startingStateName) {
        return std::make_unique<Fsm>(std::move(_states), startingStateName);
    }

    FsmStateEntries _states;
};

class MockFsmState : public FsmState {
 public:
    MOCK_METHOD(FsmAction, enter, (), (override));
    MOCK_METHOD(FsmAction, update, (), (override));
    MOCK_METHOD(void, exit, (), (override));
};

using ::testing::AtLeast;
using ::testing::Exactly;
using ::testing::Return;
using ::testing::Invoke;

UNIT_TEST_FIXTURE(FsmTest, WrongStartingStateWithEmptyFsm) {
    EXPECT_THROW(_createFsm("InvalidState"), std::exception);
}

UNIT_TEST_FIXTURE(FsmTest, WrongStartingState) {
    _addState("FirstState", std::make_unique<MockFsmState>());
    _addState("SecondState", std::make_unique<MockFsmState>());
    _addState("ThirdState", std::make_unique<MockFsmState>());
    EXPECT_THROW(_createFsm("FourthState"), std::exception);
}

UNIT_TEST_FIXTURE(FsmTest, CallEnterOnStartingState) {
    auto state = std::make_unique<MockFsmState>();
    EXPECT_CALL(*state.get(), enter())
        .Times(Exactly(1));

    _addState("TestState", std::move(state));

    auto fsm = _createFsm("TestState");
}

UNIT_TEST_FIXTURE(FsmTest, PassThroughTest) {
    auto state1 = std::make_unique<MockFsmState>();
    auto state2 = std::make_unique<MockFsmState>();
    auto state3 = std::make_unique<MockFsmState>();

    EXPECT_CALL(*state1.get(), enter())
        .Times(Exactly(1))
        .WillRepeatedly(Return(FsmAction::transition("next")));

    EXPECT_CALL(*state2.get(), enter())
        .Times(Exactly(1))
        .WillRepeatedly(Return(FsmAction::transition("next")));

    EXPECT_CALL(*state3.get(), enter())
        .Times(Exactly(1))
        .WillRepeatedly(Return(FsmAction::transition("next")));

    EXPECT_CALL(*state1.get(), exit()).Times(Exactly(1));
    EXPECT_CALL(*state2.get(), exit()).Times(Exactly(1));
    EXPECT_CALL(*state3.get(), exit()).Times(Exactly(1));

    _addState("FirstState", std::move(state1), {
        { "next", {{ "SecondState" }}}
    });
    _addState("SecondState", std::move(state2), {
        { "next", {{ "ThirdState" }}}
    });
    _addState("ThirdState", std::move(state3), {
        { "next", {{ std::string(Fsm::exitState) }}}
    });

    auto fsm = _createFsm("FirstState");
    EXPECT_TRUE(fsm->hasReachedExitState());
}

UNIT_TEST_FIXTURE(FsmTest, TransitionAfterTwoUpdateCalls) {
    auto state1 = std::make_unique<MockFsmState>();
    auto state2 = std::make_unique<MockFsmState>();

    int count = 0;

    EXPECT_CALL(*state1.get(), enter()).Times(Exactly(1));
    EXPECT_CALL(*state1.get(), exit()).Times(Exactly(1));
    EXPECT_CALL(*state1.get(), update())
        .Times(Exactly(2))
        .WillRepeatedly([&count] {
        ++count;
        return count <= 1 ? FsmAction::none() : FsmAction::transition("next");
    }
    );

    EXPECT_CALL(*state2.get(), enter())
        .Times(Exactly(1))
        .WillRepeatedly(Return(FsmAction::transition("next")));
    EXPECT_CALL(*state2.get(), exit()).Times(Exactly(1));
    EXPECT_CALL(*state2.get(), update()).Times(0);

    _addState("FirstState", std::move(state1), {
        { "next", {{ "SecondState" }}}
        });
    _addState("SecondState", std::move(state2), {
        { "next", {{ std::string(Fsm::exitState) }}}
        });

    auto fsm = _createFsm("FirstState");
    EXPECT_FALSE(fsm->hasReachedExitState());
    fsm->update();
    EXPECT_FALSE(fsm->hasReachedExitState());
    fsm->update();
    EXPECT_TRUE(fsm->hasReachedExitState());
}

UNIT_TEST_FIXTURE(FsmTest, Stop) {
    // Stopping the machine should leave the current state once and end the machine, also when the state has no transition
    // to the exit state.
    auto state = std::make_unique<MockFsmState>();
    EXPECT_CALL(*state.get(), enter()).Times(Exactly(1));
    EXPECT_CALL(*state.get(), exit()).Times(Exactly(1));
    _addState("OnlyState", std::move(state));

    auto fsm = _createFsm("OnlyState");
    EXPECT_FALSE(fsm->hasReachedExitState());
    fsm->stop();
    EXPECT_TRUE(fsm->hasReachedExitState());
    fsm->stop();
}

UNIT_TEST_FIXTURE(FsmTest, WrongTransitionName) {
    auto state1 = std::make_unique<MockFsmState>();

    EXPECT_CALL(*state1.get(), enter());
    EXPECT_CALL(*state1.get(), update())
        .Times(Exactly(1))
        .WillRepeatedly([] { return FsmAction::transition("wrongTransition"); }
    );

    _addState("FirstState", std::move(state1), {
        { "next", {{ std::string(Fsm::exitState) }}}
    });

    auto fsm = _createFsm("FirstState");
    EXPECT_THROW(fsm->update(), std::exception);
}

UNIT_TEST_FIXTURE(FsmTest, WrongTargetStateTransition) {
    auto state1 = std::make_unique<MockFsmState>();

    EXPECT_CALL(*state1.get(), enter());
    EXPECT_CALL(*state1.get(), update())
        .Times(Exactly(1))
        .WillRepeatedly([] { return FsmAction::transition("next"); }
    );

    _addState("FirstState", std::move(state1), {
        { "next", {{ "WrongState"}}}
        });

    auto fsm = _createFsm("FirstState");
    EXPECT_THROW(fsm->update(), std::exception);
}

UNIT_TEST_FIXTURE(FsmTest, RequestedTransition) {
    // A transition requested in update() should be taken after it and lose to one that update() returns. One requested
    // while another state is current should be dropped when the state is entered.
    auto state1 = std::make_unique<MockFsmState>();
    auto state2 = std::make_unique<MockFsmState>();
    auto state3 = std::make_unique<MockFsmState>();
    MockFsmState *first = state1.get();

    EXPECT_CALL(*state1.get(), enter()).WillRepeatedly(Return(FsmAction::none()));
    EXPECT_CALL(*state1.get(), update())
        .WillOnce(Invoke([first] {
            first->requestTransition("toSecond");
            return FsmAction::transition("toThird");
        }))
        .WillOnce(Return(FsmAction::none()))
        .WillOnce(Invoke([first] {
            first->requestTransition("toSecond");
            return FsmAction::none();
        }));
    EXPECT_CALL(*state1.get(), exit()).Times(Exactly(2));
    EXPECT_CALL(*state2.get(), enter()).Times(Exactly(1)).WillRepeatedly(Return(FsmAction::none()));
    EXPECT_CALL(*state3.get(), enter()).WillRepeatedly(Return(FsmAction::none()));
    EXPECT_CALL(*state3.get(), update()).WillOnce(Return(FsmAction::transition("back")));
    EXPECT_CALL(*state3.get(), exit()).Times(Exactly(1));

    _addState("FirstState", std::move(state1), {
        { "toSecond", {{ "SecondState" }}},
        { "toThird", {{ "ThirdState" }}}
    });
    _addState("SecondState", std::move(state2));
    _addState("ThirdState", std::move(state3), {
        { "back", {{ "FirstState" }}}
    });

    auto fsm = _createFsm("FirstState");
    fsm->update(); // To the third state, the request is dropped.
    first->requestTransition("toSecond");
    fsm->update(); // Back to the first, which drops the request made while it wasn't current.
    fsm->update(); // No request, stays.
    fsm->update(); // To the second.
}

UNIT_TEST_FIXTURE(FsmTest, RequestedTransitionPending) {
    // A transition requested before the current state's update() should be pending in it, and be taken after it.
    auto state1 = std::make_unique<MockFsmState>();
    auto state2 = std::make_unique<MockFsmState>();
    MockFsmState *first = state1.get();
    bool pendingInUpdate = false;

    EXPECT_CALL(*state1.get(), enter()).WillRepeatedly(Return(FsmAction::none()));
    EXPECT_CALL(*state1.get(), update()).WillOnce(Invoke([&] {
        pendingInUpdate = first->hasRequestedTransition();
        return FsmAction::none();
    }));
    EXPECT_CALL(*state1.get(), exit()).Times(Exactly(1));
    EXPECT_CALL(*state2.get(), enter()).Times(Exactly(1)).WillRepeatedly(Return(FsmAction::none()));

    _addState("FirstState", std::move(state1), {
        { "toSecond", {{ "SecondState" }}}
    });
    _addState("SecondState", std::move(state2));

    auto fsm = _createFsm("FirstState");
    EXPECT_FALSE(first->hasRequestedTransition());
    first->requestTransition("toSecond");
    fsm->update();
    EXPECT_TRUE(pendingInUpdate);
    EXPECT_FALSE(first->hasRequestedTransition());
}
