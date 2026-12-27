#pragma once

#include <cassert>
#include <algorithm>
#include <functional>
#include <ostream>
#include <memory>
#include <utility>
#include <vector>

#include "AccessibleVector.h"

namespace detail {
template<class T>
class TestTapeState {
 public:
    explicit TestTapeState(std::function<T()> callback) : _callback(std::move(callback)) {
        assert(_callback);
    }

    void tick() {
        T value = _callback();
        if (_values.empty() || _values.back() != value)
            _values.push_back(std::move(value));
    }

    const std::vector<T> &values() const {
        return _values;
    }

 private:
    std::function<T()> _callback;
    std::vector<T> _values;
};

template<class T>
class TestTapeBase {
 public:
    explicit TestTapeBase(std::shared_ptr<detail::TestTapeState<T>> state) : _state(std::move(state)) {
        assert(_state);
    }

    auto begin() const {
        return _state->values().begin();
    }

    auto end() const {
        return _state->values().end();
    }

 private:
    std::shared_ptr<detail::TestTapeState<T>> _state;
};

} // namespace detail


template<class T>
using TestTape = Accessible<detail::TestTapeBase<T>>;

template<class T>
using TestMultiTape = TestTape<AccessibleVector<T>>;

/**
 * Shortcut function to create vectors that can then be compared with `TestTape` objects inside
 * the `EXPECT_EQ` and `ASSERT_EQ` gtest macros.
 *
 * Example code:
 * ```
 * EXPECT_EQ(strengthTape, tape(2, 4, 6)); // Two +2 strength barrels.
 * ```
 */
template<class T, class... Tail>
AccessibleVector<T> tape(T first, Tail... tail) {
    return std::initializer_list<T>{std::move(first), std::move(tail)...};
}

/**
 * Same as the first `tape` overload, but for tapes of vectors, like the per-character ones.
 *
 * Example code:
 * ```
 * EXPECT_EQ(expTape.frontBack(), tape({100, 100, 100, 100}, {254, 250, 254, 254}));
 * ```
 */
template<class T, class... Tail>
AccessibleVector<AccessibleVector<T>> tape(std::initializer_list<T> first, std::initializer_list<Tail>... tail) {
    return std::initializer_list<AccessibleVector<T>>{first, tail...};
}

/**
 * Same as the overload above, but for two to four entries, any of which can be `{}` as long as one isn't. A parameter
 * pack can't deduce a type for `{}`, so there is one overload per number of entries.
 *
 * Example code:
 * ```
 * EXPECT_EQ(deadTape, tape({}, {18}, {})); // Alive -> Dead -> corpse picked up.
 * ```
 */
template<class T>
AccessibleVector<AccessibleVector<T>> tape(std::initializer_list<T> first, std::initializer_list<T> second) {
    return std::initializer_list<AccessibleVector<T>>{first, second};
}

template<class T>
AccessibleVector<AccessibleVector<T>> tape(std::initializer_list<T> first, std::initializer_list<T> second,
                                           std::initializer_list<T> third) {
    return std::initializer_list<AccessibleVector<T>>{first, second, third};
}

template<class T>
AccessibleVector<AccessibleVector<T>> tape(std::initializer_list<T> first, std::initializer_list<T> second,
                                           std::initializer_list<T> third, std::initializer_list<T> fourth) {
    return std::initializer_list<AccessibleVector<T>>{first, second, third, fourth};
}
