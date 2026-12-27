#pragma once

#include <algorithm>
#include <cassert>
#include <functional>
#include <iterator>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "SignalEndpoint.h"

/**
 * The part of a signal that doesn't depend on its arguments. It keeps the receivers' lists of incoming signals in
 * step with its connections.
 */
class SignalBase {
 public:
    SignalBase() = default;

    SignalBase(const SignalBase &) = delete;
    SignalBase &operator=(const SignalBase &) = delete;

 protected:
    ~SignalBase() = default;

    void registerReceiver(SignalEndpoint *receiver) {
        receiver->_incoming.push_back(this);
    }

    void unregisterReceiver(SignalEndpoint *receiver) {
        // An endpoint's destructor disconnects its last signal first, so a search from the back finds it at once.
        // Disconnecting N signals in another order takes N^2 steps. That's fine, a receiver has few of them.
        auto pos = std::ranges::find(receiver->_incoming.rbegin(), receiver->_incoming.rend(), this);
        assert(pos != receiver->_incoming.rend());
        receiver->_incoming.erase(std::next(pos).base());
    }

 private:
    friend class SignalEndpoint; // Disconnects itself when it's destroyed.

    virtual void disconnect(SignalEndpoint *receiver) = 0;
};

/**
 * Signal in the style of Qt: a member of an object that has something to report, which calls the functions connected
 * to it. Every connection belongs to a receiving endpoint, and ends when the receiver or the signal is destroyed. A
 * slot may connect, disconnect, or destroy the signal's owner while it's called. NOT thread-safe.
 *
 * Owners expose a signal through an accessor:
 * ```
 * [[nodiscard]] Signal<int> &valueChanged() { return _valueChanged; }
 * ```
 */
template<class... Args>
class Signal final : public SignalBase {
 public:
    Signal() = default;

    ~Signal() {
        for (const std::shared_ptr<Slot> &slot : *_slots)
            unregisterReceiver(std::exchange(slot->receiver, nullptr)); // An emission in progress skips the slot.
    }

    /**
     * @param receiver                  Endpoint whose destruction ends the connection.
     * @param call                      Function to call on each emission, with the signal's arguments or with none.
     *                                  What it refers to has to live until the connection ends.
     */
    template<class Call> requires (!std::is_member_function_pointer_v<std::remove_cvref_t<Call>>)
    void connect(SignalEndpoint *receiver, Call &&call) {
        assert(receiver);
        if constexpr (requires { call == nullptr; })
            assert(!(call == nullptr));
        std::function<void(Args...)> function;
        if constexpr (std::is_invocable_v<Call, Args...>) {
            function = std::forward<Call>(call);
        } else {
            static_assert(std::is_invocable_v<Call>, "A slot takes the signal's arguments or none.");
            function = [call = std::forward<Call>(call)](Args...) mutable { call(); };
        }
        registerReceiver(receiver);
        if (_slots.use_count() > 1)
            _slots = std::make_shared<SlotList>(*_slots); // An emission in progress goes on with the old list.
        _slots->push_back(std::make_shared<Slot>(receiver, std::move(function)));
    }

    /**
     * @param receiver                  Endpoint whose function to call, see the other overload.
     * @param method                    Member function of the receiver's class or of a base of it. It takes the
     *                                  signal's arguments or none.
     */
    template<class Receiver, class Method> requires std::is_member_function_pointer_v<Method>
    void connect(Receiver *receiver, Method method) {
        assert(method);
        connect(receiver, std::bind_front(method, receiver));
    }

    /**
     * @param receiver                  Endpoint whose connections to drop.
     */
    virtual void disconnect(SignalEndpoint *receiver) override {
        // Every call makes a new list, so disconnecting N receivers one by one takes N^2 steps. That's fine, a signal
        // has few of them.
        std::shared_ptr<SlotList> old = std::exchange(_slots, std::make_shared<SlotList>()); // Dies last. What a slot captured can own this signal or another receiver of it.
        for (const std::shared_ptr<Slot> &slot : *old) {
            if (slot->receiver == receiver) {
                slot->receiver = nullptr; // An emission in progress skips the slot.
                unregisterReceiver(receiver);
            } else {
                _slots->push_back(slot);
            }
        }
    }

    /**
     * Calls the connected functions in the order they were connected. Connections made during the call wait for the
     * next emission. A slot can destroy the signal and its owner, so the owner must not use its members after the call
     * unless it knows that no slot does.
     *
     * @param args                      Values to call them with.
     */
    void emit(Args... args) {
        std::shared_ptr<const SlotList> slots = _slots; // A slot can connect or disconnect, which replaces the list, or destroy the signal.
        for (const std::shared_ptr<Slot> &slot : *slots)
            if (slot->receiver)
                slot->call(args...);
    }

 private:
    struct Slot {
        Slot(SignalEndpoint *receiver, std::function<void(Args...)> call) : receiver(receiver), call(std::move(call)) {}

        SignalEndpoint *receiver = nullptr; // Null once disconnected or once the signal is destroyed.
        std::function<void(Args...)> call;
    };

    using SlotList = std::vector<std::shared_ptr<Slot>>;

 private:
    std::shared_ptr<SlotList> _slots = std::make_shared<SlotList>(); // Never changed while an emission goes through it.
};
