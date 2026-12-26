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
    SignalBase() = default;

    SignalBase(const SignalBase &) = delete;
    SignalBase &operator=(const SignalBase &) = delete;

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
};

/**
 * What a signal shows outside its owner: connecting and disconnecting, but not emitting.
 */
template<class... Args>
class SignalView : public SignalBase {
 public:
    /**
     * @param receiver                  Endpoint the call belongs to. The connection ends when either the receiver or
     *                                  the signal is destroyed.
     * @param call                      Function to call on each emission, with the signal's arguments or with none.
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
        _slots.push_back(std::make_shared<Slot>(receiver, std::move(function)));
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

    virtual void disconnect(SignalEndpoint *receiver) override {
        std::vector<std::shared_ptr<Slot>> dropped; // Dies last. What a slot captured can own this signal or another receiver of it.
        for (std::shared_ptr<Slot> &slot : _slots) {
            if (slot->receiver != receiver)
                continue;
            slot->receiver = nullptr; // An emission in progress skips it.
            unregisterReceiver(receiver);
            dropped.push_back(std::move(slot));
        }
        std::erase(_slots, nullptr);
    }

 protected:
    struct Slot {
        Slot(SignalEndpoint *receiver, std::function<void(Args...)> call) : receiver(receiver), call(std::move(call)) {}

        SignalEndpoint *receiver = nullptr; // Null once disconnected.
        std::function<void(Args...)> call;
    };

    SignalView() = default;

    ~SignalView() {
        for (const std::shared_ptr<Slot> &slot : _slots)
            unregisterReceiver(slot->receiver);
    }

    [[nodiscard]] const std::vector<std::shared_ptr<Slot>> &slots() const {
        return _slots;
    }

 private:
    std::vector<std::shared_ptr<Slot>> _slots;
};

/**
 * Signal in the style of Qt: a member of the object that emits it, which calls the functions connected to it. Every
 * connection belongs to a receiving endpoint, and ends when the receiver or the signal is destroyed. A slot may
 * connect, disconnect, or destroy the signal's owner while it's called. Single-threaded.
 *
 * Owners expose a signal through an accessor that returns its `SignalView`, so that only the owner emits it:
 * ```
 * [[nodiscard]] SignalView<int> &valueChanged() { return _valueChanged; }
 * ```
 */
template<class... Args>
class Signal final : public SignalView<Args...> {
 public:
    Signal() = default;

    ~Signal() {
        *_alive = false;
    }

    /**
     * Calls the connected functions in the order they were connected. Connections made during the call wait for the
     * next emission.
     *
     * @param args                      Values to call them with.
     * @return                          Whether the signal still exists. A slot can destroy its owner.
     */
    bool emit(Args... args) {
        std::shared_ptr<bool> alive = _alive;
        auto slots = this->slots();
        for (const auto &slot : slots) {
            if (!slot->receiver)
                continue;
            slot->call(args...);
            if (!*alive)
                return false;
        }
        slots.clear(); // The last reference to a slot that was disconnected meanwhile, and that slot can own the signal's owner.
        return *alive;
    }

 private:
    std::shared_ptr<bool> _alive = std::make_shared<bool>(true); // False once destroyed, for an emission in progress.
};
