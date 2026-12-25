#include <memory>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Signals/Signal.h"

class SignalTestEmitter {
 public:
    [[nodiscard]] SignalView<int> &valueChanged() {
        return _valueChanged;
    }

    void setValue(int value) {
        _valueChanged.emit(value);
    }

 private:
    Signal<int> _valueChanged;
};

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
    SignalTestEmitter emitter;
    SignalEndpoint receiver;
    std::vector<int> calls;
    emitter.valueChanged().connect(&receiver, [&](int value) { calls.push_back(value); });
    emitter.valueChanged().connect(&receiver, [&](int value) { calls.push_back(value * 10); });
    emitter.setValue(4);
    EXPECT_EQ(calls, std::vector<int>({4, 40}));
}

UNIT_TEST(Signal, ReceiverDestroyed) {
    // A connection should end when its receiver is destroyed.
    SignalTestEmitter emitter;
    int calls = 0;
    {
        SignalEndpoint receiver;
        emitter.valueChanged().connect(&receiver, [&](int) { calls++; });
        emitter.setValue(1);
    }
    emitter.setValue(2);
    EXPECT_EQ(calls, 1);
}

UNIT_TEST(Signal, EmitterDestroyed) {
    // A receiver should survive the emitter it's connected to, and forget the connection.
    SignalEndpoint receiver;
    int calls = 0;
    {
        SignalTestEmitter emitter;
        emitter.valueChanged().connect(&receiver, [&](int) { calls++; });
        emitter.setValue(1);
    }
    EXPECT_EQ(calls, 1);
}

UNIT_TEST(Signal, SlotDestroysReceiver) {
    // A slot should be able to destroy its own receiver, and the slots after it should still be called.
    SignalTestEmitter emitter;
    auto receiver = std::make_unique<SignalEndpoint>();
    SignalEndpoint other;
    std::vector<int> calls;
    emitter.valueChanged().connect(receiver.get(), [&](int) { calls.push_back(1); receiver.reset(); });
    emitter.valueChanged().connect(&other, [&](int) { calls.push_back(2); });
    emitter.setValue(0);
    emitter.setValue(0);
    EXPECT_EQ(calls, std::vector<int>({1, 2, 2}));
}

UNIT_TEST(Signal, SlotDestroysEmitter) {
    // A slot should be able to destroy the emitter, and no slot after it should be called.
    auto emitter = std::make_unique<SignalTestEmitter>();
    SignalEndpoint receiver;
    std::vector<int> calls;
    emitter->valueChanged().connect(&receiver, [&](int) { calls.push_back(1); emitter.reset(); });
    emitter->valueChanged().connect(&receiver, [&](int) { calls.push_back(2); });
    emitter->setValue(0);
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(Signal, EmitResult) {
    // An emission should tell its caller whether the signal still exists.
    auto signal = std::make_unique<Signal<>>();
    SignalEndpoint receiver;
    EXPECT_TRUE(signal->emit());
    signal->connect(&receiver, [&] { signal.reset(); });
    EXPECT_FALSE(signal->emit());
}

UNIT_TEST(Signal, SlotConnects) {
    // A connection made during an emission should be called from the next emission on.
    SignalTestEmitter emitter;
    SignalEndpoint receiver;
    std::vector<int> calls;
    emitter.valueChanged().connect(&receiver, [&](int value) {
        calls.push_back(value);
        if (value == 1)
            emitter.valueChanged().connect(&receiver, [&](int value) { calls.push_back(value * 10); });
    });
    emitter.setValue(1);
    emitter.setValue(2);
    EXPECT_EQ(calls, std::vector<int>({1, 2, 20}));
}

UNIT_TEST(Signal, SlotDestroysOtherReceiver) {
    // A slot should be able to destroy the receiver of a later slot, which then isn't called.
    SignalTestEmitter emitter;
    SignalEndpoint first;
    auto second = std::make_unique<SignalEndpoint>();
    std::vector<int> calls;
    emitter.valueChanged().connect(&first, [&](int) { calls.push_back(1); second.reset(); });
    emitter.valueChanged().connect(second.get(), [&](int) { calls.push_back(2); });
    emitter.setValue(0);
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(Signal, ReceiverConnectedTwice) {
    // A receiver connected twice should get both calls, and destroying it should end both connections.
    SignalTestEmitter emitter;
    int calls = 0;
    {
        SignalEndpoint receiver;
        emitter.valueChanged().connect(&receiver, [&](int) { calls++; });
        emitter.valueChanged().connect(&receiver, [&](int) { calls++; });
        emitter.setValue(0);
    }
    emitter.setValue(0);
    EXPECT_EQ(calls, 2);
}

UNIT_TEST(Signal, SlotWithoutArguments) {
    // A slot that takes none of the signal's arguments should be called on each emission.
    SignalTestEmitter emitter;
    SignalEndpoint receiver;
    int calls = 0;
    emitter.valueChanged().connect(&receiver, [&] { calls++; });
    emitter.setValue(4);
    emitter.setValue(5);
    EXPECT_EQ(calls, 2);
}

UNIT_TEST(Signal, MemberFunction) {
    // A signal should call a member function of the receiver or of its base class, with its arguments or with none.
    SignalTestEmitter emitter;
    SignalTestDerivedReceiver receiver;
    emitter.valueChanged().connect(&receiver, &SignalTestDerivedReceiver::add);
    emitter.setValue(4);
    emitter.setValue(5);
    EXPECT_EQ(receiver.calls, std::vector<int>({4, 5}));

    emitter.valueChanged().connect(&receiver, &SignalTestDerivedReceiver::clear);
    emitter.setValue(6);
    EXPECT_EQ(receiver.calls, std::vector<int>());
}

UNIT_TEST(Signal, Disconnect) {
    // Disconnecting a receiver should end all of its connections and leave those of others.
    SignalTestEmitter emitter;
    SignalTestReceiver receiver, other;
    emitter.valueChanged().connect(&receiver, &SignalTestReceiver::add);
    emitter.valueChanged().connect(&other, &SignalTestReceiver::add);
    emitter.valueChanged().connect(&receiver, &SignalTestReceiver::add);
    emitter.setValue(4);
    emitter.valueChanged().disconnect(&receiver);
    emitter.setValue(5);
    EXPECT_EQ(receiver.calls, std::vector<int>({4, 4}));
    EXPECT_EQ(other.calls, std::vector<int>({4, 5}));
}

UNIT_TEST(Signal, SlotOwnsReceiver) {
    // A slot should be able to own another receiver of the signal, which goes away with it.
    for (bool ownerFirst : {false, true}) {
        SignalTestEmitter emitter;
        SignalTestReceiver other;
        auto owner = std::make_unique<SignalEndpoint>();
        auto owned = std::make_shared<SignalEndpoint>();
        int calls = 0;
        if (ownerFirst)
            emitter.valueChanged().connect(owner.get(), [owned] {});
        emitter.valueChanged().connect(owned.get(), [&] { calls++; });
        if (!ownerFirst)
            emitter.valueChanged().connect(owner.get(), [owned] {});
        emitter.valueChanged().connect(&other, &SignalTestReceiver::add);
        owned.reset();
        emitter.setValue(4);
        owner.reset();
        emitter.setValue(5);
        EXPECT_EQ(calls, 1);
        EXPECT_EQ(other.calls, std::vector<int>({4, 5}));
    }
}

UNIT_TEST(Signal, SlotOwnsEmitter) {
    // A slot should be able to own the emitter, which goes away with the connection, also in the middle of an emission.
    for (bool duringEmission : {false, true}) {
        auto signal = std::make_shared<Signal<>>();
        std::weak_ptr<Signal<>> weakSignal = signal;
        Signal<> *emitter = signal.get();
        auto receiver = std::make_unique<SignalEndpoint>();
        signal->connect(receiver.get(), [signal, &receiver, duringEmission] {
            if (duringEmission)
                receiver.reset();
        });
        signal.reset();
        EXPECT_EQ(emitter->emit(), !duringEmission);
        receiver.reset();
        EXPECT_TRUE(weakSignal.expired());
    }
}
