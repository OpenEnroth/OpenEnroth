#pragma once

#include <algorithm>
#include <cassert>
#include <functional>
#include <iterator>
#include <list>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

#include "Utility/ScopeGuard.h"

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
 * slot may connect, disconnect, emit the signal again, or destroy the signal's owner while it's called. NOT
 * thread-safe.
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
        for (Slot &slot : _connections->slots)
            if (slot.receiver)
                unregisterReceiver(std::exchange(slot.receiver, nullptr)); // An emission in progress skips the slot.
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
        _connections->slots.emplace_back(receiver, std::move(function));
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
     * Ends all connections to a receiver. None of its functions is called after that, not even by an emission that is
     * in progress.
     *
     * @param receiver                  Endpoint whose connections to end.
     */
    virtual void disconnect(SignalEndpoint *receiver) override {
        assert(receiver);
        // Disconnecting N receivers one by one takes N^2 steps. That's fine, a signal has few of them.
        for (Slot &slot : _connections->slots) {
            if (slot.receiver == receiver) {
                slot.receiver = nullptr; // An emission in progress skips the slot.
                unregisterReceiver(receiver);
            }
        }
        if (_connections->emissionDepth == 0)
            removeEndedSlots(_connections.get()); // Otherwise the last emission to end removes them.
    }

    /**
     * Calls the connected functions in the order they were connected. Connections made during the call wait for the
     * next emission. A slot can destroy the signal and its owner, so the owner must not use its members after the call
     * unless it knows that no slot does.
     *
     * @param args                      Values to call them with.
     */
    void emit(Args... args) {
        std::shared_ptr<Connections> connections = _connections; // A slot can destroy the signal.
        connections->emissionDepth++;
        MM_AT_SCOPE_EXIT({
            if (--connections->emissionDepth == 0)
                removeEndedSlots(connections.get());
        });
        for (Slot &slot : connections->slots | std::views::take(connections->slots.size())) // Leaves out what a slot connects.
            if (slot.receiver)
                slot.call(args...);
    }

 private:
    struct Slot {
        Slot(SignalEndpoint *receiver, std::function<void(Args...)> call) : receiver(receiver), call(std::move(call)) {}

        SignalEndpoint *receiver = nullptr; // Null once disconnected or once the signal is destroyed.
        std::function<void(Args...)> call;
    };

    struct Connections {
        std::list<Slot> slots; // A list, because a slot has to stay where it is when it connects another one while it's called.
        int emissionDepth = 0; // How many emissions are in progress, a slot can emit the signal again.
    };

    static void removeEndedSlots(Connections *connections) {
        assert(connections->emissionDepth == 0);
        std::list<Slot> ended; // Dies last. What a slot captured can own the signal or another receiver of it.
        for (auto pos = connections->slots.begin(); pos != connections->slots.end();) {
            auto slot = pos++;
            if (!slot->receiver)
                ended.splice(ended.end(), connections->slots, slot);
        }
    }

 private:
    std::shared_ptr<Connections> _connections = std::make_shared<Connections>();
};
