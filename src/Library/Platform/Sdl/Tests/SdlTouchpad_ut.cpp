#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Platform/Sdl/SdlTouchpad.h"

static std::string processAll(const std::vector<std::pair<std::int64_t, float>> &turns) {
    // A letter for each event, given by its time and its notches. `m` is from a mouse, `S` starts a swipe on a
    // touchpad, and `s` goes on with it.
    std::string result;
    SdlTouchpad touchpad;
    for (auto [timeMs, notches] : turns) {
        PlatformWheelEvent event;
        touchpad.process(timeMs, Pointf(0, notches), 1.0f, &event);
        result += !event.isTouchpad() ? 'm' : event.isSwipeStart ? 'S' : 's';
    }
    return result;
}

static float unitsPerNotch() {
    // How far a notch of SDL's scrolls on this system, in units of the desktop.
    SdlTouchpad touchpad;
    PlatformWheelEvent event;
    touchpad.process(0, Pointf(0, 0.5f), 1.0f, &event);
    return event.pixelDelta.y / 0.5f;
}

static std::string notchesOfSwipes(const std::vector<std::pair<std::int64_t, float>> &turns, float pixelDensity) {
    // A letter for each event, given by its time and how far it scrolls in units of the desktop. `u` and `d` are a
    // notch up and one down, and `-` is none.
    std::string result;
    SdlTouchpad touchpad;
    for (auto [timeMs, distance] : turns) {
        PlatformWheelEvent event;
        touchpad.process(timeMs, Pointf(0, distance / unitsPerNotch()), pixelDensity, &event);
        result += event.angleDelta.y > 0 ? 'u' : event.angleDelta.y < 0 ? 'd' : '-';
    }
    return result;
}

UNIT_TEST(SdlTouchpad, Mouse) {
    // Whole notches should be from a mouse, unless a part of one came just before.
    EXPECT_EQ(processAll({{0, 1.0f}, {10, 1.0f}, {500, -2.0f}}), "mmm");
    EXPECT_EQ(processAll({{0, 0.9f}, {10, 1.0f}, {20, 2.0f}, {600, 1.0f}}), "Sssm");
}

UNIT_TEST(SdlTouchpad, Swipes) {
    // A swipe should go on while it coasts, and the next one should start after a pause, in the other direction, or
    // with more speed than the last one has left.
    EXPECT_EQ(processAll({{0, 0.1f}, {16, 0.5f}, {32, 2.5f}, {48, 2.1f}, {400, 0.1f}}), "SsssS");
    EXPECT_EQ(processAll({{0, 0.5f}, {16, 0.5f}, {32, -0.1f}, {48, -0.2f}}), "SsSs");
    std::vector<std::pair<std::int64_t, float>> turns;
    for (int i = 0; i < 30; i++)
        turns.emplace_back(i * 16, 3.1f - 0.1f * i); // Coasts for half a second.
    turns.emplace_back(30 * 16, 1.5f);
    turns.emplace_back(31 * 16, 3.5f);
    EXPECT_EQ(processAll(turns), "S" + std::string(29, 's') + "Ss");
}

UNIT_TEST(SdlTouchpad, Notches) {
    // A swipe should be one notch once it's long enough, however long it gets. A short one should be none. The pixels
    // in a unit of the desktop should make no difference.
    for (float pixelDensity : {1.0f, 2.0f}) {
        EXPECT_EQ(notchesOfSwipes({{0, 5.0f}, {16, 14.0f}, {32, 3.0f}, {48, 50.0f}, {64, 50.0f}, {500, -25.0f}}, pixelDensity), "--u--d");
        EXPECT_EQ(notchesOfSwipes({{0, 5.0f}, {16, 14.0f}, {500, 14.0f}, {516, 5.0f}}, pixelDensity), "----");
    }
}
