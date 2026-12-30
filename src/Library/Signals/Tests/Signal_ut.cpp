#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Signals/Signal.h"

class SignalTestReceiver : public SignalEndpoint {
 public:
    void add(int value) {
        calls.push_back(value);
    }

    void clear() {
        calls.clear();
    }

    std::vector<int> calls;
};

class SignalTestDerivedReceiver : public SignalTestReceiver {};

UNIT_TEST(Signal, CallsInConnectionOrder) {
    // Every connected function should be called with the emitted value, in the order they were connected.
    Signal<std::string> signal;
    SignalEndpoint receiver;
    std::vector<std::string> calls;
    signal.connect(&receiver, [&](std::string value) { calls.push_back("first " + value); });
    signal.connect(&receiver, [&](std::string value) { calls.push_back("second " + value); });
    signal.emit("call");
    EXPECT_EQ(calls, std::vector<std::string>({"first call", "second call"}));
}

UNIT_TEST(Signal, ReceiverDestroyed) {
    // A connection should end when its receiver is destroyed.
    Signal<int> signal;
    int calls = 0;
    {
        SignalEndpoint receiver;
        signal.connect(&receiver, [&](int) { calls++; });
        signal.emit(1);
    }
    signal.emit(2);
    EXPECT_EQ(calls, 1);
}

UNIT_TEST(Signal, SignalDestroyed) {
    // A connection should end when its signal is destroyed. The receiver is destroyed at the end of the test, and
    // shouldn't touch the signal any more.
    SignalEndpoint receiver;
    int calls = 0;
    {
        Signal<int> signal;
        signal.connect(&receiver, [&](int) { calls++; });
        signal.emit(1);
    }
    EXPECT_EQ(calls, 1);
}

UNIT_TEST(Signal, SlotDestroysReceiver) {
    // A slot should be able to destroy its own receiver, and the slots after it should still be called.
    Signal<int> signal;
    auto receiver = std::make_unique<SignalEndpoint>();
    SignalEndpoint other;
    std::vector<int> calls;
    signal.connect(receiver.get(), [&](int) { calls.push_back(1); receiver.reset(); });
    signal.connect(&other, [&](int) { calls.push_back(2); });
    signal.emit(0);
    signal.emit(0);
    EXPECT_EQ(calls, std::vector<int>({1, 2, 2}));
}

UNIT_TEST(Signal, SlotDestroysSignal) {
    // A slot should be able to destroy the signal, and no slot after it should be called.
    auto signal = std::make_unique<Signal<int>>();
    SignalEndpoint receiver;
    std::vector<int> calls;
    signal->connect(&receiver, [&](int) { calls.push_back(1); signal.reset(); });
    signal->connect(&receiver, [&](int) { calls.push_back(2); });
    signal->emit(0);
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(Signal, SlotDisconnectsReceiverAndDestroysSignal) {
    // A slot should be able to disconnect a later receiver and then destroy the signal, and no slot after it should be
    // called.
    auto signal = std::make_unique<Signal<int>>();
    SignalEndpoint first, second;
    std::vector<int> calls;
    signal->connect(&first, [&](int) { calls.push_back(1); signal->disconnect(&second); signal.reset(); });
    signal->connect(&second, [&](int) { calls.push_back(2); });
    signal->emit(0);
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(Signal, SlotConnects) {
    // A connection made during an emission should be called from the next emission on.
    Signal<int> signal;
    SignalEndpoint receiver;
    std::vector<int> calls;
    signal.connect(&receiver, [&](int value) {
        calls.push_back(value);
        if (value == 1)
            signal.connect(&receiver, [&](int value) { calls.push_back(value * 10); });
    });
    signal.emit(1);
    signal.emit(2);
    EXPECT_EQ(calls, std::vector<int>({1, 2, 20}));
}

UNIT_TEST(Signal, SlotDestroysOtherReceiver) {
    // A slot should be able to destroy the receiver of a later slot, which then isn't called.
    Signal<int> signal;
    SignalEndpoint first;
    auto second = std::make_unique<SignalEndpoint>();
    std::vector<int> calls;
    signal.connect(&first, [&](int) { calls.push_back(1); second.reset(); });
    signal.connect(second.get(), [&](int) { calls.push_back(2); });
    signal.emit(0);
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(Signal, SlotConnectsAndDestroysOtherReceiver) {
    // A slot should be able to make a connection and then destroy the receiver of a later slot, which then isn't
    // called.
    Signal<int> signal;
    SignalEndpoint first;
    auto second = std::make_unique<SignalEndpoint>();
    std::vector<int> calls;
    signal.connect(&first, [&](int) {
        calls.push_back(1);
        signal.connect(&first, [&](int) { calls.push_back(3); });
        second.reset();
    });
    signal.connect(second.get(), [&](int) { calls.push_back(2); });
    signal.emit(0);
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(Signal, SlotReconnectsOtherReceiver) {
    // When a slot disconnects a later receiver and connects it again, only the new function should be called, from the
    // next emission on.
    Signal<int> signal;
    SignalEndpoint first, second;
    std::vector<int> calls;
    signal.connect(&first, [&](int value) {
        calls.push_back(value);
        if (value == 1) {
            signal.disconnect(&second);
            signal.connect(&second, [&](int value) { calls.push_back(value * 100); });
        }
    });
    signal.connect(&second, [&](int value) { calls.push_back(value * 10); });
    signal.emit(1);
    signal.emit(2);
    EXPECT_EQ(calls, std::vector<int>({1, 2, 200}));
}

UNIT_TEST(Signal, NestedEmissionDisconnects) {
    // When a slot emits the signal again and that disconnects a receiver, neither emission should call it any more,
    // so it can be destroyed right away.
    Signal<int> signal;
    SignalEndpoint first, third;
    auto second = std::make_unique<SignalEndpoint>();
    std::vector<std::pair<std::string, int>> calls;
    signal.connect(&first, [&](int value) {
        calls.emplace_back("first", value);
        if (value == 1) {
            signal.emit(2);
        } else {
            signal.disconnect(second.get());
            second.reset();
        }
    });
    signal.connect(second.get(), [&](int value) { calls.emplace_back("second", value); });
    signal.connect(&third, [&](int value) { calls.emplace_back("third", value); });
    signal.emit(1);
    EXPECT_EQ(calls, (std::vector<std::pair<std::string, int>>({{"first", 1}, {"first", 2}, {"third", 2}, {"third", 1}})));
}

UNIT_TEST(Signal, NestedEmissionDestroysSignal) {
    // When a slot emits the signal again and that destroys the signal, no slot should be called after that, and the
    // slot of the outer emission should be able to finish.
    auto signal = std::make_unique<Signal<int>>();
    SignalEndpoint first, second;
    std::vector<std::pair<std::string, int>> calls;
    signal->connect(&first, [&, name = std::string("the first slot of the signal")](int value) {
        if (value == 1)
            signal->emit(2);
        else
            signal.reset();
        calls.emplace_back(name, value); // The name belongs to the slot, so it has to outlive the signal.
    });
    signal->connect(&second, [&](int value) { calls.emplace_back("second", value); });
    signal->emit(1);
    EXPECT_EQ(calls, (std::vector<std::pair<std::string, int>>({{"the first slot of the signal", 2}, {"the first slot of the signal", 1}})));
}

UNIT_TEST(Signal, ReceiverOfSeveralSignals) {
    // A receiver should lose only the connection of a signal that is destroyed, and destroying the receiver should end
    // the rest.
    auto first = std::make_unique<Signal<int>>();
    Signal<int> second, third;
    std::vector<int> calls;
    {
        SignalEndpoint receiver;
        for (Signal<int> *signal : {first.get(), &second, &third})
            signal->connect(&receiver, [&](int value) { calls.push_back(value); });
        first.reset();
        second.emit(2);
        third.emit(3);
    }
    second.emit(4);
    third.emit(5);
    EXPECT_EQ(calls, std::vector<int>({2, 3}));
}

UNIT_TEST(Signal, SlotWithoutArguments) {
    // A slot that takes none of the signal's arguments should be called on each emission.
    Signal<int> signal;
    SignalEndpoint receiver;
    int calls = 0;
    signal.connect(&receiver, [&] { calls++; });
    signal.emit(4);
    signal.emit(5);
    EXPECT_EQ(calls, 2);
}

UNIT_TEST(Signal, MemberFunction) {
    // A signal should call a member function of the receiver or of its base class, with its arguments or with none.
    Signal<int> signal;
    SignalTestDerivedReceiver receiver;
    signal.connect(&receiver, &SignalTestDerivedReceiver::add);
    signal.emit(4);
    signal.emit(5);
    EXPECT_EQ(receiver.calls, std::vector<int>({4, 5}));

    signal.connect(&receiver, &SignalTestDerivedReceiver::clear);
    signal.emit(6);
    EXPECT_EQ(receiver.calls, std::vector<int>());
}

UNIT_TEST(Signal, Disconnect) {
    // Disconnecting a receiver should end all of its connections and leave those of others.
    Signal<int> signal;
    SignalTestReceiver receiver, other;
    signal.connect(&receiver, &SignalTestReceiver::add);
    signal.connect(&other, &SignalTestReceiver::add);
    signal.connect(&receiver, &SignalTestReceiver::add);
    signal.emit(4);
    signal.disconnect(&receiver);
    signal.emit(5);
    EXPECT_EQ(receiver.calls, std::vector<int>({4, 4}));
    EXPECT_EQ(other.calls, std::vector<int>({4, 5}));
}

UNIT_TEST(Signal, SlotOwnsReceiver) {
    // A slot should be able to own another receiver of the signal, which goes away with it, also when the slot's
    // connection ends in the middle of an emission.
    for (auto [ownerFirst, duringEmission] : {std::pair(false, false), std::pair(false, true), std::pair(true, false), std::pair(true, true)}) {
        Signal<int> signal;
        SignalTestReceiver other;
        auto owner = std::make_unique<SignalEndpoint>();
        auto owned = std::make_shared<SignalEndpoint>();
        int calls = 0;
        auto connectOwner = [&] {
            signal.connect(owner.get(), [owned, &owner, duringEmission] {
                if (duringEmission)
                    owner.reset();
            });
        };
        if (ownerFirst)
            connectOwner();
        signal.connect(owned.get(), [&] { calls++; });
        if (!ownerFirst)
            connectOwner();
        signal.connect(&other, &SignalTestReceiver::add);
        owned.reset();
        signal.emit(4);
        owner.reset();
        signal.emit(5);
        EXPECT_EQ(calls, 1);
        EXPECT_EQ(other.calls, std::vector<int>({4, 5}));
    }
}

UNIT_TEST(Signal, SlotOwnsSignal) {
    // A slot should be able to own the signal, which goes away with the connection, also in the middle of an emission.
    for (bool duringEmission : {false, true}) {
        auto signal = std::make_shared<Signal<>>();
        std::weak_ptr<Signal<>> weakSignal = signal;
        Signal<> *signalPtr = signal.get();
        auto receiver = std::make_unique<SignalEndpoint>();
        signal->connect(receiver.get(), [signal, &receiver, duringEmission] {
            if (duringEmission)
                receiver.reset();
        });
        signal.reset();
        signalPtr->emit();
        EXPECT_EQ(weakSignal.expired(), duringEmission);
        receiver.reset();
        EXPECT_TRUE(weakSignal.expired());
    }
}
