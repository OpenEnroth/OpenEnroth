#pragma once

#include <algorithm>
#include <cassert>
#include <functional>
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
    explicit SignalBase(SignalEndpoint *owner) : _owner(owner) {
        assert(owner);
    }

    SignalBase(const SignalBase &) = delete;
    SignalBase &operator=(const SignalBase &) = delete;

    [[nodiscard]] SignalEndpoint *owner() const {
        return _owner;
    }

    /**
     * @param receiver                  Endpoint whose connections to drop. Destroying an endpoint calls this for each
     *                                  signal connected into it.
     */
    virtual void disconnect(SignalEndpoint *receiver) = 0;

 protected:
    ~SignalBase() = default;

    void registerReceiver(SignalEndpoint *receiver) {
        receiver->_incoming.push_back(this);
    }

    void unregisterReceiver(SignalEndpoint *receiver) {
        auto pos = std::ranges::find(receiver->_incoming, this);
        assert(pos != receiver->_incoming.end());
        receiver->_incoming.erase(pos);
    }

 private:
    SignalEndpoint *_owner = nullptr;
};

template<class... Args>
class Signal;

/**
 * What a signal shows outside its owner: connecting and disconnecting, but not emitting.
 */
template<class... Args>
class SignalView {
 public:
    explicit SignalView(Signal<Args...> *signal) : _signal(signal) {}

    /**
     * @param receiver                  Endpoint the call belongs to. The connection ends when either the receiver or
     *                                  the signal's owner is destroyed.
     * @param call                      Function to call on each emission, with the signal's arguments or with none.
     */
    template<class Call> requires (!std::is_member_function_pointer_v<std::remove_cvref_t<Call>>)
    void connect(SignalEndpoint *receiver, Call &&call) {
        _signal->connect(receiver, std::forward<Call>(call));
    }

    /**
     * @param receiver                  Endpoint whose function to call, see the other overload.
     * @param method                    Member function of the receiver's class or of a base of it, like
     *                                  `&HouseScreen::leave`. It takes the signal's arguments or none.
     */
    template<class Receiver, class Method> requires std::is_member_function_pointer_v<Method>
    void connect(Receiver *receiver, Method method) {
        _signal->connect(receiver, method);
    }

    /**
     * @param receiver                  Endpoint whose connections to drop.
     */
    void disconnect(SignalEndpoint *receiver) {
        _signal->disconnect(receiver);
    }

 private:
    Signal<Args...> *_signal = nullptr;
};

/**
 * Signal in the style of Qt: a member of the endpoint that emits it, which calls the functions connected to it. Every
 * connection belongs to a receiving endpoint, and ends when the receiver or the signal is destroyed. A slot may
 * connect, disconnect, or destroy the signal's owner while it's called. Single-threaded.
 *
 * Owners expose a signal through an accessor that returns `view()`, so that only the owner emits it:
 * ```
 * [[nodiscard]] SignalView<int> valueChanged() { return _valueChanged.view(); }
 * ```
 */
template<class... Args>
class Signal final : public SignalBase {
 public:
    /**
     * @param owner                     Endpoint that emits the signal, it holds it as a member.
     */
    explicit Signal(SignalEndpoint *owner) : SignalBase(owner) {}

    ~Signal() {
        *_alive = false;
        for (const std::shared_ptr<Slot> &slot : _slots)
            if (slot->receiver)
                unregisterReceiver(slot->receiver);
    }

    [[nodiscard]] SignalView<Args...> view() {
        return SignalView<Args...>(this);
    }

    /**
     * @param receiver                  Endpoint the call belongs to.
     * @param call                      Function to call on each emission, with the signal's arguments or with none.
     */
    template<class Call> requires (!std::is_member_function_pointer_v<std::remove_cvref_t<Call>>)
    void connect(SignalEndpoint *receiver, Call &&call) {
        assert(receiver);
        std::function<void(Args...)> function;
        if constexpr (std::is_invocable_v<Call, Args...>) {
            function = std::forward<Call>(call);
        } else {
            static_assert(std::is_invocable_v<Call>, "A slot takes the signal's arguments or none.");
            function = [call = std::forward<Call>(call)](Args...) mutable { call(); };
        }
        assert(function);
        registerReceiver(receiver);
        _slots.push_back(std::make_shared<Slot>(receiver, std::move(function)));
    }

    /**
     * @param receiver                  Endpoint whose function to call.
     * @param method                    Member function of the receiver's class or of a base of it. It takes the signal's
     *                                  arguments or none.
     */
    template<class Receiver, class Method> requires std::is_member_function_pointer_v<Method>
    void connect(Receiver *receiver, Method method) {
        if constexpr (std::is_invocable_v<Method, Receiver *, Args...>) {
            connect(receiver, [receiver, method](Args... args) { std::invoke(method, receiver, args...); });
        } else {
            connect(receiver, [receiver, method] { std::invoke(method, receiver); });
        }
    }

    virtual void disconnect(SignalEndpoint *receiver) override {
        std::erase_if(_slots, [&](const std::shared_ptr<Slot> &slot) {
            if (slot->receiver != receiver)
                return false;
            slot->receiver = nullptr; // An emission in progress skips it.
            unregisterReceiver(receiver);
            return true;
        });
    }

    /**
     * Calls the connected functions in the order they were connected. Connections made during the call wait for the next
     * emission.
     *
     * @return                          Whether the signal still exists. A slot can destroy its owner.
     */
    bool emit(Args... args) {
        std::shared_ptr<bool> alive = _alive;
        std::vector<std::shared_ptr<Slot>> slots = _slots;
        for (const std::shared_ptr<Slot> &slot : slots) {
            if (!slot->receiver)
                continue;
            slot->call(args...);
            if (!*alive)
                return false;
        }
        return true;
    }

 private:
    struct Slot {
        Slot(SignalEndpoint *receiver, std::function<void(Args...)> call) : receiver(receiver), call(std::move(call)) {}

        SignalEndpoint *receiver = nullptr; // Null once disconnected.
        std::function<void(Args...)> call;
    };

    std::vector<std::shared_ptr<Slot>> _slots;
    std::shared_ptr<bool> _alive = std::make_shared<bool>(true); // False once destroyed, for an emission in progress.
};
