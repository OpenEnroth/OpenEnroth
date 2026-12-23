#pragma once

#include <array>
#include <cstddef>

#include "Engine/GameType.h"

/**
 * Storage for one value per party slot. There are always 5 slots, which is MM8's party size, and `operator[]` reaches
 * all of them. Iteration and `size()` cover only the running game's slots, 5 on MM8 and 4 otherwise.
 */
template<class T>
class PartySlots {
 public:
    T &operator[](size_t index) { return _slots[index]; }
    const T &operator[](size_t index) const { return _slots[index]; }

    size_t size() const { return gameType() == GAME_TYPE_MM8 ? _slots.size() : 4; }
    bool empty() const { return size() == 0; }
    T *data() { return _slots.data(); }
    const T *data() const { return _slots.data(); }
    T *begin() { return data(); }
    T *end() { return data() + size(); }
    const T *begin() const { return data(); }
    const T *end() const { return data() + size(); }

    void fill(const T &value) { _slots.fill(value); } // All 5 slots.

 private:
    std::array<T, 5> _slots;
};
