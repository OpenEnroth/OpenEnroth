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
        for (Connection &connection : _state->connections) {
            if (connection.receiver) {
                unregisterReceiver(connection.receiver);
                connection.receiver = nullptr;
            }
        }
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
        _state->connections.emplace_back(receiver, std::move(function));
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
        std::list<Connection> disconnected; // Destroyed after the loop, because a slot can own `this`.
        // Disconnecting N receivers one by one takes N^2 steps. That's fine, a signal has few of them.
        for (auto pos = _state->connections.begin(); pos != _state->connections.end();) {
            auto connection = pos++;
            if (connection->receiver == receiver) {
                connection->receiver = nullptr;
                unregisterReceiver(receiver);
                if (_state->emissionDepth == 0) // Otherwise the last emission to end removes it.
                    disconnected.splice(disconnected.end(), _state->connections, connection);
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
        std::shared_ptr<State> state = _state; // A slot can destroy the signal.
        state->emissionDepth++;
        MM_AT_SCOPE_EXIT({
            if (--state->emissionDepth == 0)
                cleanup(state.get());
        });
        for (Connection &connection : state->connections | std::views::take(state->connections.size())) // Leaves out what a slot connects.
            if (connection.receiver)
                connection.call(args...);
    }

 private:
    struct State;

    static void cleanup(State *state) {
        assert(state->emissionDepth == 0);
        std::list<Connection> disconnected; // Destroyed after the loop, because a slot can own another receiver, and destroying that changes the list.
        for (auto pos = state->connections.begin(); pos != state->connections.end();) {
            auto connection = pos++;
            if (!connection->receiver)
                disconnected.splice(disconnected.end(), state->connections, connection);
        }
    }

 private:
    struct Connection {
        Connection(SignalEndpoint *receiver, std::function<void(Args...)> call) : receiver(receiver), call(std::move(call)) {}

        SignalEndpoint *receiver = nullptr; // Null once disconnected or once the signal is destroyed.
        std::function<void(Args...)> call;
    };

    struct State {
        std::list<Connection> connections; // A list, because a slot can connect another one while it runs. A vector could grow then, and move the running function in memory.
        int emissionDepth = 0; // How many emissions are in progress, a slot can emit the signal again.
    };

    std::shared_ptr<State> _state = std::make_shared<State>();
};
